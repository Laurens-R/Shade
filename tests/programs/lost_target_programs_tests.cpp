//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/runtime.hpp>

#include "added_numbers.hpp"
#include "compiled_source.hpp"

namespace {
    constexpr std::string_view error = "main.shade:3: The object that contains the target was released during the assignment. | ";

    //the destructor of 1 releases everything that can contain a target, and so does the constructor of `maker`
    constexpr std::string_view types = "struct killer { i32 id; destructor() { add(id); if (id == 1) { release_all(); } } } struct maker { constructor() { add(8); release_all(); } } struct holder { owned ref killer k; owned killer[] list; owned ref maker m; owned maker[] makers; } struct item { owned ref killer k; } "
                                       "owned ref holder owner; owned item[] items; owned ref killer[] killers; func release_all() { owner := null; items := null; killers := null; } func create_killer(i32 id) -> owned ref killer { return new { id = id }; } func create_list(i32 id) -> owned killer[] { return { { id = id } }; } bool c = true; ";

    std::string create_source(const std::string_view start, const std::string_view statement) {
        return std::string(types) + std::string(start) + "\n" + std::string(statement) + " add(9);";
    }

    constexpr std::string_view holder_start = "owner := new holder(); ref holder h := owner; h.k := new { id = 1 }; h.list := { { id = 1 } };";

    /// The statement gives an owner in `h` another object, while its old object releases `h` itself.
    void expect_lost(const std::string_view statement, const std::string_view numbers) {
        expect_end(create_source(holder_start, statement), std::string(numbers) + std::string(error));
    }
}

TEST(lost_target_programs, destructor_releases_the_object_with_the_target) {
    //the list is released as a part of the holder, and its element does the same as the old object
    expect_lost("h.k := new { id = 2 };", "1 1 ");
    expect_lost("owner.k := new { id = 2 };", "1 1 ");
    expect_lost("h.k <- create_killer(2);", "1 1 ");
    expect_lost("h.k := c ? new { id = 2 } : null;", "1 1 ");
    expect_lost("h.k <- c ? create_killer(2) : create_killer(3);", "1 1 ");
    expect_lost("h.list := { { id = 2 } };", "1 1 ");
    expect_lost("h.list := killer[3];", "1 1 ");
    expect_lost("h.list <- create_list(2);", "1 1 ");
    //nothing is stored after the release
    expect_end(create_source(holder_start, "h.k := null;"), "1 1 9 | ");
    expect_end(create_source(holder_start, "h.k := c ? null : new { id = 2 };"), "1 1 9 | ");
}

TEST(lost_target_programs, field_of_this) {
    expect_end("struct killer { i32 id; destructor() { add(id); if (id == 1) { owner := null; } } } struct holder { owned ref killer k; func set() {\n k := new { id = 2 }; } } owned ref holder owner; owner := new holder(); owner.k := new { id = 1 }; owner.set(); add(9);", "1 " + std::string(error));
}

TEST(lost_target_programs, constructor_releases_the_object_with_the_target) {
    constexpr std::string_view start = "owner := new holder(); ref holder h := owner; h.k := new { id = 5 };";

    expect_end(create_source(start, "h.m := new maker();"), "8 5 " + std::string(error));
    expect_end(create_source(start, "h.makers := maker[2];"), "8 5 8 " + std::string(error));
}

TEST(lost_target_programs, element_of_a_dynamic_array) {
    expect_end(create_source("i32 n = 2; items := item[n]; items[1].k := new { id = 1 }; items[0].k := new { id = 3 };", "items[1].k := new { id = 2 };"), "1 3 " + std::string(error));
    expect_end(create_source("items := item[2]; items[1].k := new { id = 1 }; item[] r := items; ref item i := r[1];", "i.k <- create_killer(2);"), "1 " + std::string(error));
    expect_end(create_source("killers := { new { id = 3 }, new { id = 1 } };", "killers[1] := new { id = 2 };"), "1 3 " + std::string(error));
}

namespace {
    /// Nothing here has a destructor or constructor.
    constexpr std::string_view circle_types = "struct link { owned ref link next := null; owned link[] list := null; i32 v; } func create_link(i32 v) -> owned ref link { return new { v = v }; } func create_links() -> owned link[] { return link[2]; } bool c = true; ";

    /// A circle of `count` objects, which are owned by each other and by nothing else. `a` is one of them.
    std::string create_circle(const size_t count, const std::string_view statement) {
        std::string source = std::string(circle_types) + "func run() { owned ref link first := new { v = 0 }; ref link a := first; ref link last := first; for (i32 i = 1; i < " + std::to_string(count) + "; ++i) { last.next := new { v = i }; last := last.next; } last.next <- first;\n";

        return source + std::string(statement) + " add(9); } run();";
    }

    void expect_lost_circle(const std::string_view statement) {
        for (const size_t count : {size_t{1}, size_t{2}, size_t{3}}) {
            expect_end(create_circle(count, statement), error);
        }
    }
}

TEST(lost_target_programs, objects_that_own_each_other_in_a_circle) {
    expect_lost_circle("a.next := new link();");
    expect_lost_circle("a.next := new { v = 5 };");
    expect_lost_circle("a.next <- create_link(5);");
    expect_lost_circle("owned ref link other <- create_link(5); a.next <- other;");
    expect_lost_circle("a.next := c ? new { v = 5 } : null;");

    for (const size_t count : {size_t{1}, size_t{2}, size_t{3}}) {
        //nothing is stored after the release
        expect_end(create_circle(count, "a.next := null;"), "9 | ");
        //the circle is opened first
        expect_end(create_circle(count, "owned ref link rest <- a.next; a.next := new { v = 5 }; add(a.next.v);"), "5 9 | ");
    }
}

TEST(lost_target_programs, arrays_that_own_each_other_in_a_circle) {
    //the element `a` owns the array that contains it, directly or through one or two others
    const std::vector<std::string_view> circles = {
        "owned link[] nodes := link[2]; ref link a := nodes[1]; a.list <- nodes;",
        "owned link[] nodes := link[2]; ref link a := nodes[1]; a.list := link[3]; a.list[2].list <- nodes;",
        "owned link[] nodes := link[2]; ref link a := nodes[1]; a.list := link[3]; a.list[2].next := new link(); a.list[2].next.list <- nodes;"
    };

    for (const auto &circle : circles) {
        for (const auto *const statement : {"a.list := link[4];", "a.list := { { v = 1 }, { v = 2 } };", "a.list <- create_links();"}) {
            expect_end(std::string(circle_types) + "func run() { " + std::string(circle) + "\n" + statement + " add(9); } run();", error);
        }

        expect_end(std::string(circle_types) + "func run() { " + std::string(circle) + "\na.list := null; add(9); } run();", "9 | ");
    }
}

TEST(lost_target_programs, element_that_owns_its_own_array) {
    //the target is an element with an owner, and not a field
    constexpr std::string_view types = "struct tree { owned ref tree[] children := null; i32 v; } ";

    for (const auto *const statement : {"t.children[1] := new tree();", "t.children[1] := new { v = 5 };"}) {
        expect_end(std::string(types) + "func run() { owned ref tree root := new tree(); ref tree t := root; t.children := owned ref tree[2]; t.children[1] <- root;\n" + statement + " add(9); } run();", error);
    }

    expect_end(std::string(types) + "func run() { owned ref tree root := new tree(); ref tree t := root; t.children := owned ref tree[2]; t.children[1] := new { v = 4 };\nt.children[1] := new { v = 5 }; add(t.children[1].v); } run();", "5 | ");
}

TEST(lost_target_programs, linked_list_without_a_circle) {
    constexpr std::string_view functions = "func insert(ref link n, i32 v) { owned ref link added := new { v = v }; added.next <- n.next; n.next <- added; } func remove(ref link n) { n.next <- n.next.next; } func show(ref link n) { for (ref link i := n; i !== null; i := i.next) { add(i.v); } } ";

    expect_end(std::string(circle_types) + std::string(functions) + "func run() { owned ref link list <- create_link(0);\ninsert(list, 3); insert(list, 1); insert(list.next, 2); show(list); remove(list); show(list); remove(list.next); show(list); remove(list); show(list); } run();", "0 1 2 3 0 2 3 0 2 0 | ");
    //also if the old rest of the list is long
    expect_end(std::string(circle_types) + "func run() { owned ref link list <- create_link(0);\nfor (i32 i = 0; i < 100000; ++i) { owned ref link added := new { v = i }; added.next <- list.next; list.next <- added; } add(list.next.v); list.next := new { v = 7 }; add(list.next.v); add(list.next.next :== null ? 1 : 0); } run();", "99999 7 1 | ");
}

TEST(lost_target_programs, tree_without_a_circle) {
    constexpr std::string_view types = "struct tree { owned ref tree left := null; owned ref tree right := null; i32 v; func insert(i32 value) { if (value < v) { if (left :== null) { left := new { v = value }; } else { left.insert(value); } } else { if (right :== null) { right := new { v = value }; } else { right.insert(value); } } } func show() { if (left !== null) { left.show(); } add(v); if (right !== null) { right.show(); } } } ";

    //the last statements move a part of the tree up, and replace a part with one that it owned
    expect_end(std::string(types) + "func run() { owned ref tree t := new { v = 5 };\nt.insert(2); t.insert(8); t.insert(1); t.insert(3); t.insert(7); t.insert(9); t.show(); t.left <- t.left.right; t.show(); t.right := new { v = 6 }; t.show(); } run();", "1 2 3 5 7 8 9 3 5 7 8 9 3 5 6 | ");
}

TEST(lost_target_programs, target_that_still_exists) {
    constexpr std::string_view start = "owner := new holder(); ref holder h := owner; h.k := new { id = 2 }; h.list := { { id = 3 } };";

    expect_end(create_source(start, "h.k := new { id = 4 }; h.k <- create_killer(5); h.list := { { id = 6 } }; h.list <- create_list(7); add(h.k.id); add(h.list[0].id);"), "2 4 3 6 5 7 9 | 7 5 ");
    //another object is released, and the target is in a variable
    expect_end(create_source("holder h; h.k := new { id = 1 }; owner := new holder();", "h.k := new { id = 2 }; add(owner :== null ? 1 : 0);"), "1 1 9 | 2 ");
    //the memory of the target is used again, but the object is another one
    std::string numbers;

    for (int32_t index = 0; index < 999; ++index) {
        numbers += "0 ";
    }

    expect_end(create_source("func run() { for (i32 i = 0; i < 1000; ++i) { owned ref holder h := new holder(); h.k := new { id = 0 }; h.k.id = 2; if (i < 999) { h.k.id = 0; } } }", "run();"), numbers + "2 9 | ");
}

TEST(lost_target_programs, assignments_inside_each_other) {
    //the destructor of 1 gives `second` another object, of which the old one can release one of the two targets
    const auto create_nested_source = [](const std::string_view released) {
        return "struct killer { i32 id; destructor() { add(id); if (id == 1) {\nsecond.k := new { id = 3 }; add(5); } if (id == 2) { " + std::string(released) + " } } } struct holder { owned ref killer k; } owned ref holder first; owned ref holder second; first := new holder(); second := new holder(); first.k := new { id = 1 }; second.k := new { id = 2 };\nfirst.k := new { id = 4 }; add(9);";
    };
    constexpr std::string_view text = ": The object that contains the target was released during the assignment. | ";

    expect_end(create_nested_source(""), "1 2 5 9 | 3 4 ");
    expect_end(create_nested_source("first := null;"), "1 2 5 main.shade:4" + std::string(text));
    expect_end(create_nested_source("second := null;"), "1 2 main.shade:3" + std::string(text));
    expect_end(create_nested_source("first := null; second := null;"), "1 2 main.shade:3" + std::string(text));
}

TEST(lost_target_programs, end_of_the_program_while_a_target_is_watched) {
    //the slot of the function does not exist anymore when the memory of the holder is given back
    const auto create_ending_source = [&](const std::string_view statement) {
        return "i32 zero = 0; struct ender { i32 id; destructor() { add(id);\n" + std::string(statement) + " } } struct holder { owned ref ender e; } owned ref holder h := new holder(); h.e := new { id = 1 }; func change() { h.e := new { id = 2 }; } change(); add(9);";
    };

    expect_end(create_ending_source("exit 3;"), "1 | ");
    expect_end(create_ending_source("id = 1 / zero;"), "1 main.shade:3: An integer is divided by zero. | ");
}

namespace {
    struct hosted_file {
        int32_t id;
    };

    struct hosted_holder {
        shade::owned_reference<hosted_file> k;
    };

    /// What the host owns while the program assigns to a part of it.
    shade::owned_reference<hosted_holder> kept_holder;
    shade::owned_array<hosted_holder> kept_holders;

    void keep(shade::owned_reference<hosted_holder> holder) {
        kept_holder = std::move(holder);
    }

    void keep_all(shade::owned_array<hosted_holder> holders) {
        kept_holders = std::move(holders);
    }

    void release_kept() {
        kept_holder.reset();
        kept_holders.reset();
    }

    std::string describe_hosted_run(const std::string_view statements, const bool is_debug_build) {
        constexpr std::string_view declarations = "@external_host func keep(owned ref holder h); @external_host func keep_all(owned holder[] h); @external_host func release_kept(); struct file { i32 id; destructor() { if (id == 1) { release_kept(); } } } struct holder { owned ref file k; }\n";
        shade::runtime runtime;
        runtime.add_struct<hosted_file>("file").field<&hosted_file::id>("id");
        runtime.add_struct<hosted_holder>("holder").field<&hosted_holder::k>("k");
        runtime.add_function<&keep>("keep");
        runtime.add_function<&keep_all>("keep_all");
        runtime.add_function<&release_kept>("release_kept");

        if (const auto loaded = runtime.load(compile_source(std::string(declarations) + "func main() { " + std::string(statements) + " }", is_debug_build)); !loaded) {
            return "load error: " + loaded.error().front().text;
        }

        const auto result = runtime.run();
        release_kept();

        return result ? "exit code " + std::to_string(*result) + ", blocks " + std::to_string(runtime.get_memory_usage().block_count) : result.error().what();
    }

    void expect_hosted_run(const std::string_view statements, const std::string_view description) {
        SCOPED_TRACE(statements);
        EXPECT_EQ(describe_hosted_run(statements, true), description) << "in a debug build";
        EXPECT_EQ(describe_hosted_run(statements, false), description) << "in a release build";
    }
}

TEST(lost_target_programs, host_releases_the_object_with_the_target) {
    constexpr std::string_view lost = "main.shade:2: The object that contains the target was released during the assignment.";

    expect_hosted_run("owned ref holder h := new holder(); h.k := new { id = 1 }; ref holder r := h; keep(<- h); r.k := new { id = 2 };", lost);
    //the host releases the elements itself, so the block of the array has no steps
    expect_hosted_run("owned holder[] h := holder[2]; h[1].k := new { id = 1 }; holder[] r := h; keep_all(<- h); r[1].k := new { id = 2 };", lost);
    //the host releases something else
    expect_hosted_run("owned ref holder h := new holder(); h.k := new { id = 1 }; keep(new holder()); ref holder r := h; r.k := new { id = 2 };", "exit code 0, blocks 0");
}

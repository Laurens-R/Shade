//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>

#include "parsed_source.hpp"

namespace {
    const std::string declarations =
        "struct point { i32 x; ref i32 link; const i32 fixed; const ref i32 view; func reset(point other) { } } struct node { owned ref node next; i32 value; ref func(i32) -> i32 action; } "
        "func find() -> ref point { return null; } func copy() -> point { return point(); } func make() -> owned ref node { return null; } func twice(i32 x) -> i32 { return x; } func next() -> i32 { return 1; } "
        "func f(i32 a, i64 b, u8 u, f64 d, bool t, string s, point p, node m, i32[] n, ref i32 r, ref i32 q, ptr i32 k, ptr i32 l, owned ref node o, owned ref node w, ref point e, ref string y, "
        "const i32 c, const ref i32 v, const point g, ref func(i32) -> i32 h, point[2] i) {\n";

    const std::string fixed_address = "Only a variable, field or element can be used before `:=` and `<-`. The result of a call only exists during the statement, and `this` always refers to the same value.";
    const std::string constant_target = "This is `const`, or a part of something that is, so it cannot be changed.";
    const std::string released_target = "This value is released after the statement, so it cannot be assigned to. Only a call that returns a `ref`, `ptr` or dynamic array can be used here.";
    const std::string function_has_no_value = "A function cannot be changed. Use `:=` to refer to another function.";
    const std::string only_in_statement = "An assignment has no value, so it cannot be used inside an expression.";

    std::string target_without_address(const std::string &type) {
        return "The address of a `" + type + "` cannot change. Use `=` to change the value.";
    }

    std::string needs_move(const std::string &type) {
        return "The type `" + type + "` needs `:=` for `null` and `new`, and `<-` for every other value.";
    }

    std::string cannot_move(const std::string &type, const std::string &target_type) {
        return "A value of the type `" + type + "` cannot be moved to `" + target_type + "`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.";
    }

    std::string cannot_use(const std::string &type) {
        return "This operator cannot be used with the type `" + type + "`.";
    }

    /// The statements must be valid, and give this AST.
    void expect_statements(const std::vector<std::pair<std::string_view, std::string_view>> &statements) {
        for (const auto &[statement, expected] : statements) {
            SCOPED_TRACE(statement);
            parsed_source source((declarations + std::string(statement) + " }").c_str());
            EXPECT_EQ(source.describe_errors(), "");
            EXPECT_EQ(describe_function(source.get_function("f")), expected);
        }
    }

    /// Every statement must give only this error. It is reported at the first place where the given text is found.
    void expect_invalid_statements(const std::string &message, const std::vector<std::pair<std::string, std::string>> &statements) {
        for (const auto &[statement, position_text] : statements) {
            SCOPED_TRACE(statement);
            parsed_source source((declarations + statement + " }").c_str());
            EXPECT_EQ(source.describe_errors(), "2:" + std::to_string(statement.find(position_text) + 1) + " " + message + "\n");
            EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
        }
    }
}

//see /docs/language/types/references.md#assigning-to-references
TEST(assignments, value_and_address) {
    expect_statements({
        {"r = 5;", "(= r 5)"}, {"r = q;", "(= r q)"}, {"k = r;", "(= k r)"}, {"o = w;", "(= o w)"}, {"e = p;", "(= e p)"}, {"y = null;", "(= y null)"}, {"find() = p;", "(= find[] p)"}, {"find().x = 1;", "(= find[].x 1)"},
        {"n := n;", "(:= n n)"}, {"n = n;", "(= n n)"}, {"r := a;", "(:= r a)"}, {"r := q;", "(:= r q)"}, {"r := null;", "(:= r null)"}, {"k := a;", "(:= k a)"}, {"k := 0xFFFF;", "(:= k 0xFFFF)"}, {"k := ptr(b + 8);", "(:= k ptr((+ b 8)))"}, {"k := null;", "(:= k null)"},
        {"o := null;", "(:= o null)"}, {"h := twice;", "(:= h twice)"}, {"h := null;", "(:= h null)"}, {"m.action := twice;", "(:= m.action twice)"}, {"m.next := null;", "(:= m.next null)"},
        {"p.link := a;", "(:= p.link a)"}, {"i[0].link := a;", "(:= (at i 0).link a)"}, {"find().link := a;", "(:= find[].link a)"},
        {"ref i32 x := a;", "(define x (:= x a))"}, {"const ref i32 x := 5;", "(define x (:= x 5))"}, {"ptr i32 x := 0xFFFF;", "(define x (:= x 0xFFFF))"}, {"owned ref node x := null;", "(define x (:= x null))"}, {"ref func(i32) -> i32 x := twice;", "(define x (:= x twice))"}
    });

    expect_invalid_statements(target_without_address("i32"), {{"a := 5;", ":="}, {"a := r;", ":="}, {"a := null;", ":="}, {"p.x := a;", ":="}, {"n[0] := a;", ":="}, {"i32 x := a;", ":="}});
    expect_invalid_statements(target_without_address("string"), {{"s := null;", ":="}});
    expect_invalid_statements(needs_move("owned ref node"), {{"o := w;", ":="}, {"o := m;", ":="}, {"o := make();", ":="}, {"m.next := o;", ":="}, {"owned ref node x := o;", ":="}, {"owned ref node x = o;", "= o"}});
    expect_invalid_statements(function_has_no_value, {{"h = twice;", "="}, {"m.action = twice;", "="}, {"h = null;", "="}});
}

//see /docs/language/types/references.md#moving
TEST(assignments, moving) {
    expect_statements({
        {"a <- 5;", "(<- a 5)"}, {"a <- a + 1;", "(<- a (+ a 1))"}, {"s <- \"a\";", "(<- s \"a\")"}, {"s <- null;", "(<- s null)"}, {"n <- null;", "(<- n null)"}, {"p <- copy();", "(<- p copy[])"}, {"a <- p.x;", "(<- a p.x)"},
        {"r <- q;", "(<- r q)"}, {"r <- null;", "(<- r null)"}, {"r <- p.link;", "(<- r p.link)"}, {"e <- find();", "(<- e find[])"}, {"k <- l;", "(<- k l)"}, {"h <- m.action;", "(<- h m.action)"}, {"h <- twice;", "(<- h twice)"},
        {"o <- w;", "(<- o w)"}, {"o <- make();", "(<- o make[])"}, {"o <- m.next;", "(<- o m.next)"}, {"m.next <- o;", "(<- m.next o)"}, {"o <- null;", "(<- o null)"},
        {"i32 x <- a;", "(define x (<- x a))"}, {"ref i32 x <- r;", "(define x (<- x r))"}, {"owned ref node x <- make();", "(define x (<- x make[]))"}, {"point x <- point();", "(define x (<- x point()))"}
    });

    expect_invalid_statements(cannot_move("ref i32", "i32"), {{"a <- r;", "<-"}, {"i32 x <- r;", "<-"}, {"p.x <- p.link;", "<-"}});
    expect_invalid_statements(cannot_move("i32", "ref i32"), {{"r <- a;", "<-"}, {"ref i32 x <- a;", "<-"}});
    expect_invalid_statements(cannot_move("i64", "ref i32"), {{"r <- 5;", "<-"}});
    expect_invalid_statements(cannot_move("ptr i32", "ref i32"), {{"r <- k;", "<-"}});
    expect_invalid_statements(cannot_move("ref i32", "ptr i32"), {{"k <- r;", "<-"}});
    expect_invalid_statements(cannot_move("node", "owned ref node"), {{"o <- m;", "<-"}});
    expect_invalid_statements(cannot_move("owned ref node", "node"), {{"m <- o;", "<-"}, {"m <- make();", "<-"}});
}

//see /docs/compiler/type-checker.md#targets
TEST(assignments, targets) {
    expect_invalid_statements(fixed_address, {{"find() := p;", ":="}, {"find() <- e;", "<-"}, {"make() := null;", ":="}});
    expect_invalid_statements(released_target, {{"copy() = p;", "="}, {"copy().x = 1;", "="}, {"copy().x += 1;", "+="}, {"copy().x <- 1;", "<-"}, {"copy().link := a;", ":="}, {"make() = m;", "="}, {"make().value = 1;", "="}});
    expect_invalid_statements(constant_target, {
        {"c = 1;", "="}, {"c += 1;", "+="}, {"c <- 1;", "<-"}, {"v = 1;", "="}, {"v := a;", ":="}, {"v <- r;", "<-"}, {"g = p;", "="}, {"g.x = 1;", "="}, {"g.x -= 1;", "-="}, {"g.link := a;", ":="}, {"g.link <- r;", "<-"},
        {"p.fixed = 1;", "="}, {"p.view = 1;", "="}, {"p.view := a;", ":="}
    });

    //what a reference refers to is not a part of the constant that contains it
    expect_statements({{"g.link = 5;", "(= g.link 5)"}, {"g.link += 5;", "(+= g.link 5)"}, {"copy().link = 5;", "(= copy[].link 5)"}});

    parsed_source source("struct point { i32 x; func set(point other, ref point link) { this = other; this.x += 1; x = 1; } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("point::set")), "(= this other) (+= this.x 1) (= x 1)");

    expect_errors("struct point { func set(point other) {\nthis := other; } }", "2:6 " + fixed_address + "\n");
    expect_errors("struct point { func set(ref point other) {\nthis <- other; } }", "2:6 " + fixed_address + "\n");
}

//see /docs/language/structs.md#fields-in-a-constructor
TEST(assignments, constant_fields_in_a_constructor) {
    const std::string fields = "struct point { i32 x; } const i32 global = 1; struct s { const i32 a; const i32 b = 5; const ref i32 r; const ptr i32 k; const point p; const ref func() g; const i32[2] n; i32 c; ";
    const std::string parameters = "(i32 x, ref i32 y, ptr i32 z, point q, const i32 d, s other) {\n";

    for (const auto &[statement, expected] : std::vector<std::pair<std::string, std::string>>{
        {"a = x;", "(= a x)"}, {"this.a = x;", "(= this.a x)"}, {"a <- x;", "(<- a x)"}, {"b = x;", "(= b x)"}, {"p = q;", "(= p q)"}, {"p <- q;", "(<- p q)"},
        {"r := x;", "(:= r x)"}, {"this.r := y;", "(:= this.r y)"}, {"r <- y;", "(<- r y)"}, {"r := null;", "(:= r null)"}, {"k := x;", "(:= k x)"}, {"k <- z;", "(<- k z)"}, {"g := null;", "(:= g null)"},
        {"if (x) { a = 1; } else { a = 2; }", "(if bool(x) {(= a 1)}) (else {(= a 2)})"}
    }) {
        SCOPED_TRACE(statement);
        parsed_source source((fields + "constructor" + parameters + statement + " } }").c_str());
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("s::constructor")), expected);

        //every other function of the struct can only use the field
        const parsed_source method((fields + "func change" + parameters + statement + " } }").c_str());
        EXPECT_FALSE(method.context.get_errors().empty());

        for (const auto &error : method.context.get_errors()) {
            EXPECT_EQ(error.message.to_c_string(), constant_target);
        }
    }

    const auto expect_error = [&](const std::string &statement, const std::string &position_text, const std::string &message) {
        expect_errors(fields + "constructor" + parameters + statement + " } }", "2:" + std::to_string(statement.find(position_text) + 1) + " " + message + "\n");
    };

    for (const auto &[statement, position_text] : std::vector<std::pair<std::string, std::string>>{
        //this changes a value that the field already has, or a part of it
        {"a += 1;", "+="}, {"this.b -= 1;", "-="}, {"p.x = 1;", "="}, {"this.p.x = 1;", "="}, {"n[0] = 1;", "="},
        //a value cannot be changed through a `const ref` or `const ptr`
        {"r = x;", "="}, {"this.r = x;", "="}, {"k = x;", "="},
        //something else that is constant
        {"other.a = 1;", "="}, {"other.r := x;", ":="}, {"d = 1;", "="}, {"global = 1;", "="}, {"const i32 local = 1; local = 2;", "= 2"}
    }) {
        expect_error(statement, position_text, constant_target);
    }

    expect_error("a := x;", ":=", constant_target);
    expect_error("a <- y;", "<-", cannot_move("ref i32", "const i32"));

    expect_errors("struct s { const i32 a; destructor() {\na = 1; } }", "2:3 " + constant_target + "\n");
    expect_errors("struct s { const i32 a; } struct t { constructor(s x) {\nx.a = 1; } }", "2:5 " + constant_target + "\n");
    expect_errors("struct s { const i32 a; constructor() { } } s x;\nx.a = 1;", "2:5 " + constant_target + "\n");
    //a parameter hides the field
    expect_errors("struct s { const i32 a; constructor(const i32 a) { this.a = a;\na = 1; } }", "2:3 " + constant_target + "\n");
}

TEST(assignments, constant_fields_of_a_generic_struct) {
    const std::string box = "struct box<T> { const T value; const T[] items; constructor(T v, T[] i) { value <- v; this.value <- v; items := i; } } ";
    parsed_source source((box + "func f(i32[] i, ref i32 r) { box<i32>(1, i); box<ref i32>(r, null); }").c_str());
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("box<i32>::constructor")), "(<- value v) (<- this.value v) (:= items i)");
    EXPECT_EQ(describe_function(source.get_function("box::constructor")), "(<- value v) (<- this.value v) (:= items i)");

    //which operator is needed depends on the argument
    expect_errors("struct box<T> { const T value; constructor(T v) { value = v; } }\nfunc f(ref i32 r) { box<i32>(1); box<ref i32>(r); }", "2:34 `box<ref i32>::constructor` cannot be used: This is `const`, or a part of something that is, so it cannot be changed (1:57).\n");
    expect_errors("struct box<T> { const T value; constructor(ref i32 v) { this.value := v; } }\nfunc f(ref i32 r) { box<ref i32>(r); box<i32>(r); }", "2:38 `box<i32>::constructor` cannot be used: This is `const`, or a part of something that is, so it cannot be changed (1:68).\n");
    expect_errors("struct box<T> { const T value; constructor(T v) {\nvalue += v; } }", "2:7 " + constant_target + "\n");
}

//see /docs/compiler/parser/expressions.md#compound-operators
TEST(assignments, compound_operators) {
    expect_statements({
        {"a += 1;", "(+= a 1)"}, {"a -= a * 2;", "(-= a (* a 2))"}, {"a *= -1;", "(*= a (- 1))"}, {"a /= 2;", "(/= a 2)"}, {"a %= 2;", "(%= a 2)"}, {"a &= 1;", "(&= a 1)"}, {"a |= 1;", "(|= a 1)"}, {"a ^= 1;", "(^= a 1)"}, {"a <<= 2;", "(<<= a 2)"}, {"a >>= 2;", "(>>= a 2)"},
        {"r += 1;", "(+= r 1)"}, {"k -= q;", "(-= k q)"}, {"p.x += n[0];", "(+= p.x (at n 0))"}, {"find().x *= 2;", "(*= find[].x 2)"},
        //the target is executed once
        {"n[next()] += 1;", "(+= (at n next[]) 1)"},
        //only the value has a conversion node, because the target is written as well
        {"b += a;", "(+= b i64(a))"}, {"a += i32(b);", "(+= a i32(b))"}, {"a += d;", "(+= a d)"}, {"d *= a;", "(*= d f64(a))"}, {"s += a;", "(+= s string(a))"}, {"s += 'b';", "(+= s 98)"}, {"a += t;", "(+= a i32(t))"}, {"a <<= b;", "(<<= a b)"}
    });

    for (const auto &[statement, type] : std::vector<std::pair<std::string, std::string>>{{"b += a;", "i64"}, {"a += d;", "f64"}, {"u += 1;", "u8"}, {"s += a;", "string"}, {"a <<= b;", "i32"}, {"r -= d;", "f64"}}) {
        SCOPED_TRACE(statement);
        parsed_source source((declarations + statement + " }").c_str());
        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_type_of(source.get_function("f")->ast->front()), type);
    }

    for (const std::string statement : {"a = b;", "r := a;", "a <- 5;"}) {
        SCOPED_TRACE(statement);
        parsed_source source((declarations + statement + " }").c_str());
        EXPECT_EQ(source.get_function("f")->ast->front().related_type_expression, nullptr);
    }

    expect_invalid_statements(cannot_use("point"), {{"p += 1;", "p"}, {"e += 1;", "e"}, {"a += p;", "p;"}});
    expect_invalid_statements(cannot_use("i32[]"), {{"n += 1;", "n"}});
    expect_invalid_statements(cannot_use("f64"), {{"d &= 1;", "d"}, {"d <<= 1;", "d"}});
    expect_invalid_statements(cannot_use("string"), {{"s -= s;", "s"}});
    expect_invalid_statements("`null` has no type here, because nothing around it determines one.", {{"a += null;", "null"}});
    expect_invalid_statements(function_has_no_value, {{"h += 1;", "+="}});
}

//see /docs/language/expressions.md#assignment-operators
TEST(assignments, result_of_a_compound_operator_must_fit) {
    const auto cannot_become = [](const std::string &from, const std::string &to) {
        return "A value of the type `" + from + "` cannot be converted to `" + to + "` automatically.";
    };

    expect_invalid_statements(cannot_become("i64", "i32"), {{"a += b;", "+="}, {"a -= b;", "-="}, {"a *= b;", "*="}, {"a /= b;", "/="}, {"a %= b;", "%="}, {"a &= b;", "&="}, {"a |= b;", "|="}, {"a ^= b;", "^="}, {"r -= b;", "-="}, {"p.x += b;", "+="}, {"n[0] += b;", "+="}});
    expect_invalid_statements(cannot_become("i32", "u8"), {{"u += a;", "+="}});
    expect_invalid_statements(cannot_become("string", "i32"), {{"a += s;", "+="}});
    //a shift has the type of its left operand
    expect_statements({{"a >>= b;", "(>>= a b)"}, {"u <<= a;", "(<<= u a)"}, {"t += a;", "(+= t a)"}, {"u += u8(a);", "(+= u u8(a))"}});

    expect_errors("func add<T, U>(T a, U b) { a += b; }\nfunc f(i32 x, i64 y) { add(y, x); add(x, y); }", "2:35 `add<i32, i64>` cannot be used: A value of the type `i64` cannot be converted to `i32` automatically (1:30).\n");
}

//see /docs/compiler/parser/expressions.md#assignments-inside-an-expression
TEST(assignments, only_in_a_statement) {
    const std::string hint = " Write a space after the `<` to compare with a negative number.";
    const std::string multiple = "Multiple assignments in expression.";

    expect_invalid_statements(only_in_statement, {{"if (a += 1) { }", "+="}, {"if (r := a) { }", ":="}, {"twice(a += 1);", "+="}, {"a = (a += 1);", "+="}, {"a + (a <- b);", "<-"}, {"n[a = 1];", "="}, {"while (a <<= 1) { }", "<<="}});
    expect_invalid_statements(only_in_statement + hint, {{"if (a<-1) { }", "<-"}, {"while (a <-1.5) { }", "<-"}});
    expect_invalid_statements(multiple, {{"a = b += 1;", "+="}, {"r := q := a;", ":= a"}, {"a += b = 1;", "= 1"}});
    expect_invalid_statements(multiple + hint, {{"t = a<-1;", "<-"}});
    expect_statements({{"if (a < -1) { }", "(if (< a (- 1)) {})"}, {"for (i32 x = 0; x < 5; x += 1) { }", "(for (define x (= x 0)) (< x 5) (+= x 1) {})"}, {"a<-1;", "(<- a 1)"}});
}

//see /docs/language/functions.md#default-values and /docs/language/types/references.md#in-a-declaration
TEST(assignments, default_values) {
    const std::string needs_address = "A declaration with the type `ref i32` needs an address. Use `:=` instead of `=`.\n";

    expect_errors("struct s { ref i32 a := null; ptr i32 b := 0xFFFF; i32 c <- 5; owned ref s d <- null; } func f(ref i32 a := null, ptr i32 b := 0xFFFF, i32 c = 5) { }", "");
    expect_errors("struct s {\ni32 a := 5; }", "2:7 " + target_without_address("i32") + "\n");
    expect_errors("struct s {\nref i32 a <- 5; }", "2:11 " + cannot_move("i64", "ref i32") + "\n");
    expect_errors("struct s {\nref i32 a = null; }", "2:11 " + needs_address);
    expect_errors("func f(\ni32 a := 5) { }", "2:7 " + target_without_address("i32") + "\n");
    expect_errors("func f(\nref i32 a = null) { }", "2:11 " + needs_address);
    expect_errors("func f(\nowned ref s a = null) { } struct s { }", "2:15 " + needs_move("owned ref s") + "\n");
    expect_errors("func f(\ni32 a <- 5) { }", "2:7 Unexpected token after the name. Only `=` or `:=` with a value can follow it.\n");

    //the answer depends on the argument, so it is given for each instance
    expect_errors("struct box<T> { T value := null; } func f(box<ref i32> a, box<ptr i32> b, box<owned ref i32> c) { }", "");
    expect_errors("struct box<T> { T value := null; }\nfunc f(box<i32> a) { }", "2:8 `box<i32>` cannot be used: The address of a `i32` cannot change. Use `=` to change the value (1:25).\n");
    expect_errors("struct box<T> { func get(T value = null) { } }\nfunc f(box<string> a, box<ref i32> b) { a.get(); b.get(); }", "2:52 `box<ref i32>::get` cannot be used: A declaration with the type `ref i32` needs an address. Use `:=` instead of `=` (1:34).\n");
}

//see /docs/language/generics/using-parameters.md#storing-a-value-of-a-generic-type
TEST(assignments, generic_code) {
    const std::string code = "struct node { } struct box<T> { T value; func move(T v) { value <- v; } func set(T v) { value = v; } func clear() { value <- T(); } } ";
    parsed_source source((code + "func f(box<i32> a, box<ref i32> b, box<owned ref node> c, i32 x, ref i32 r, owned ref node o) { a.move(x); b.move(r); c.move(<- o); a.set(x); b.set(r); a.clear(); b.clear(); c.clear(); }").c_str());
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("box<ref i32>::move")), "(<- value v)");
    EXPECT_EQ(describe_function(source.get_function("box<ref i32>::set")), "(= value v)");
    EXPECT_EQ(describe_function(source.get_function("box<owned ref node>::clear")), "(<- value owned ref node())");
    EXPECT_EQ(describe_function(source.get_function("box::move")), "(<- value v)");

    //only an address can be given to a `ref`, so this depends on the argument
    const std::string reference = "func g<T>(T v) { T a; a := null; }\nfunc f(ref i32 r, i32 x) { g<ref i32>(r); g(x); }";
    expect_errors(reference, "2:43 `g<i32>` cannot be used: The address of a `i32` cannot change. Use `=` to change the value (1:25).\n");

    //this is wrong whatever the argument is
    expect_errors("func g<T>(T v) {\nref T a <- 5; }", "2:9 " + cannot_move("i64", "ref T") + "\n");
    expect_errors("func g<T>(const T v) {\nv <- v; }", "2:3 " + constant_target + "\n");

    const std::string sum = "func add<T>(T a, T b) { a += b; }\nfunc f(i32 x, string s, bool t) { add(x, x); add(s, s); add(t, t); }";
    expect_errors(sum, "2:57 `add<bool>` cannot be used: This operator cannot be used with the type `bool` (1:27).\n");
}

//see /docs/compiler/parser/expressions.md#moved-arguments
TEST(assignments, moved_arguments) {
    const std::string functions = "struct node { i32 x; func add(owned ref node n) { } } struct holder { constructor(owned ref node n) { } } func store(owned ref node n) { } func show<T>(T x) { } func take(i32 x) { } func pair(i32 x, owned ref node n) { } "
                                  "func pick(owned ref node n) { } func pick(i32 x) -> i32 { return x; } func pick(ref node n) -> string { return \"\"; } ";
    const std::string body = "func f(i32 a, ref i32 r, owned ref node b, node c, ref node d, ref func(owned ref node) g) {\n";

    for (const auto &[statement, expected] : std::vector<std::pair<std::string, std::string>>{
        {"store(<- b);", "store[(<- b)]"}, {"take(<- a);", "take[(<- a)]"}, {"take(<- a + 1);", "take[(<- (+ a 1))]"}, {"store(<- null);", "store[(<- null)]"}, {"pair(a, <- b);", "pair[a (<- b)]"},
        {"c.add(<- b);", "c.add[(<- b)]"}, {"holder(<- b);", "holder[(<- b)]"}, {"g(<- b);", "(call g (<- b))"}, {"show(<- b);", "show[(<- b)]"}, {"pick(<- b);", "pick[(<- b)]"}, {"pick(<- a);", "pick[(<- a)]"}, {"pick(<- d);", "pick[(<- d)]"}
    }) {
        SCOPED_TRACE(statement);
        parsed_source source((functions + body + statement + " }").c_str());
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    parsed_source source((functions + body + "show(<- b); show(<- r); show(r); show(<- a); pick(<- d); pick(<- b); }").c_str());
    ASSERT_EQ(source.describe_errors(), "");
    const auto &nodes = *source.get_function("f")->ast;

    //a moved argument gives the complete type, and an ordinary one the underlying type
    for (const auto &[index, path] : std::vector<std::pair<size_t, std::string_view>>{{0, "show<owned ref node>"}, {1, "show<ref i32>"}, {2, "show<i32>"}, {3, "show<i32>"}}) {
        EXPECT_EQ(nodes[index].related_function_definition, source.get_function(path)) << path;
        EXPECT_NE(nodes[index].related_function_definition, nullptr) << path;
    }

    EXPECT_EQ(describe_type_of(nodes[4]), "string");
    EXPECT_EQ(describe_type_of(nodes[5]), "<void>");

    const auto &argument = nodes[0].get_argument_node(0);
    EXPECT_EQ(argument.type, shade::ast_node_types::move);
    EXPECT_EQ(describe_type_of(argument), "owned ref node");
    EXPECT_EQ(describe_node(argument.get_child_node(0)), "b");

    //a conversion is not a call, and a move needs a value
    for (const auto &[statement, column, message] : std::vector<std::tuple<std::string, std::string, std::string>>{
        {"i32(<- a);", "5", only_in_statement}, {"ptr(<- a);", "5", only_in_statement}, {"node(<- c);", "1", "The type `node` has no constructor, so it cannot be created from values between parentheses."},
        {"take(a <- 1);", "8", only_in_statement + " Write a space after the `<` to compare with a negative number."}, {"(<- a);", "2", only_in_statement}
    }) {
        SCOPED_TRACE(statement);
        parsed_source invalid_source((functions + body + statement + " }").c_str());
        EXPECT_EQ(invalid_source.describe_errors(), "2:" + column + " " + message + "\n");
        EXPECT_EQ(describe_function(invalid_source.get_function("f")), "<error>");
    }

    //the same holds if the type is only known in an instance
    expect_errors("struct node { constructor(i32 x) { } } func create<T>(i32 x) { T(<- x); }\nfunc f() { create<node>(1); create<i32>(1); }", "2:29 `create<i32>` cannot be used: An assignment has no value, so it cannot be used inside an expression (1:66).\n");

    for (const std::string statement : {"take(<-);", "take(<- <- a);", "take(a, <-);"}) {
        SCOPED_TRACE(statement);
        const parsed_source invalid_source((functions + body + statement + " }").c_str());
        EXPECT_EQ(invalid_source.context.get_errors().size(), 1) << invalid_source.describe_errors();
        EXPECT_TRUE(invalid_source.has_only_errors_with_position()) << invalid_source.describe_errors();
    }
}

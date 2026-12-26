//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_SCOPE_TRACKER_HPP
#define SHADE_SCOPE_TRACKER_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/code_place.hpp>

#include "../../ast/variable_identity.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../storage_place.hpp"
#include "released_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Keeps what must be released in each open block and statement of a function. See /docs/compiler/code-generation/objects-and-ownership.md#lifetimes.
    class scope_tracker {
        private:
            enum class scope_kind {
                /// A block with the statements of modules that are in no other block. The end function releases its values.
                program,
                /// Has variables, and the temporary values that a reference refers to.
                block,
                /// Has the other temporary values.
                statement,
                /// One pass through code that runs several times inside a statement. It is a statement of its own, because the next pass uses the same places again.
                pass
            };

            struct scope {
                scope_kind kind = scope_kind::block;
                /// Where a flag gets its first value.
                code_place start;
                /// Only if the whole statement may not run, although the block around it does: a place before it that always runs.
                std::optional<code_place> place_before;
                /// The number of parts around the current code that may not run, such as a branch of a `? :`.
                size_t optional_part_count = 0;
                /// In the order in which they got their value.
                std::vector<released_value> values;
                /// The nodes of new values that a reference refers to, so that they belong to the block and not to this statement.
                std::vector<const ast_node *> referred_values;
            };

            function_context &p_context;
            /// The innermost scope is at the end.
            std::vector<scope> p_scopes;

            void open(scope_kind kind);

            /// The innermost scope for a variable, or for a value that a reference refers to.
            scope &get_block();
            /// The innermost scope for a temporary value.
            scope &get_statement();
            /// The scope to which the value of this node belongs.
            scope &find_scope_of(const ast_node &value);
            /// The same for a value that must be released there. Throws if that is not possible.
            scope &get_scope_of(const ast_node &value);

            /// A new place for a value, or for something that belongs to it.
            storage_place add_place(const ast_node &value, size_t size, size_t alignment);
            /// Where a flag or address for the value of this node gets its first value. Nothing if the code that releases it only runs if the current code did.
            std::optional<code_place> find_first_place(const ast_node &value);
            /// Gives a new flag that is `false` from the first place on, if there is one.
            slot_number add_flag(const std::optional<code_place> &first_place);
            /// The same for something with this place. The flag is in the same kind of memory.
            storage_place add_flag(const storage_place &place, const std::optional<code_place> &first_place);

            /// The address of the value, or of the address of the object.
            register_number emit_address(const released_value &value);
            [[nodiscard]] std::optional<storage_place> find_flag(const released_value &value) const;
            void release(const released_value &value, bool is_final);
            void release(const scope &scope);

        public:
            explicit scope_tracker(function_context &context);

            /// Starts the block that only ends with the program. The end function already has values in it.
            void open_program(std::vector<released_value> values = {});
            /// Ends that block in the start function. Returns the values that the end function must release, in the order in which they got their value.
            std::vector<released_value> take_program_values();

            /// Starts a block.
            void open_block();
            /// Starts a statement, or a condition, of which the temporary values are released directly after it has been calculated.
            void open_statement();
            /// The same for a statement that may not run, although the block around it does. The place is before it, and always runs.
            void open_optional_statement(const code_place &place_before);
            /// Starts a pass through code that runs several times inside a statement or block.
            void open_pass();
            /// Ends the innermost scope. Its values are released, unless the code never reaches the end.
            void close();

            /// Adds a variable to the innermost block. Must be done after it got its value. Ignores a type that needs no release.
            void add_variable(const variable_identity &variable, const type_expression &type, const source_position &position);

            /// For a reference of this type that is stored: the new value that it refers to, or that contains what it refers to, exists until the end of the block.
            void keep_until_end_of_block(const ast_node &value, const type_expression &target);

            /// Makes a place for a temporary value that needs no release.
            register_number add_temporary(const ast_node &value, const type_expression &type);
            /// Makes a place for a temporary value that needs a release. The code writes the value to the address that it receives, and the current statement releases it.
            register_number emit_temporary(const ast_node &value, const type_expression &type, const std::function<void(register_number)> &emit_value);
            /// The same for an object with its own memory, for that of a function value, or for a dynamic array, which also has a length. The address can be null.
            void add_temporary_object(const ast_node &value, const type_expression &type, register_number object, std::optional<register_number> length = std::nullopt);

            /// Makes the struct of a lambda, which exists until the end of the block. In code that runs several times inside a block, each pass releases it. The code writes the captured variables to the address that it receives.
            register_number emit_lambda(const ast_node &value, const type_expression &type, const std::function<void(register_number)> &emit_value);

            /// Gives a new flag for `add_part`. It is `false` if the current code does not run.
            slot_number add_flag();
            /// Adds something that is only released if the flag is `true`, because normally something else becomes its owner. For an owned type, the place contains the address of the object, and the length of an array.
            /// If the value is in a block of the memory manager, the slot contains the address of that block. The memory of the block is then given back after the last part with this flag has been released.
            void add_part(const type_expression &type, slot_number slot, uint64_t offset, slot_number flag, const source_position &position, bool is_in_block = false);

            /// For code that may not run, although the statement around it does.
            void emit_optional_part(const std::function<void()> &emit_code);

            /// The number of open scopes.
            [[nodiscard]] size_t get_count() const;
            /// For code that leaves scopes: releases the values of all scopes except the first ones, the innermost scope first. The scopes stay open for the code after it.
            void release_down_to(size_t remaining_count);
    };
} // shade

#endif //SHADE_SCOPE_TRACKER_HPP

//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPE_TRANSLATOR_HPP
#define SHADE_TYPE_TRANSLATOR_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>

namespace shade {
    struct function_definition;
    struct type_definition;
    struct type_expression;

    /// How a value is stored. See /docs/compiler/code-generation/structs-and-references.md#how-a-value-is-stored.
    enum class storage_kind {
        /// A number, `bool`, enum or `ptr`.
        one_register,
        /// A `ref`: an address, and the size of what it refers to. Also a `T[]`: an address, and the number of elements.
        reference,
        /// A struct or fixed array. The value of an expression is the address of the memory that contains it.
        in_memory
    };

    /// Tells how a type of Shade is stored in the bytecode. See /docs/compiler/code-generation/bytecode.md#types.
    class type_translator {
        private:
            /// Throws if a value of the struct needs something that is not supported yet. A struct can own another object of the same struct, so the ones that have been checked are skipped.
            static void check_struct(const type_definition &type, std::vector<const type_definition *> &checked_structs);
            static storage_kind get_storage(const type_expression &type, std::vector<const type_definition *> &checked_structs);

        public:
            /// Throws for a type that is not supported yet.
            static storage_kind get_storage(const type_expression &type);

            /// The type of the register that has the value. Only for a type that is stored in one register.
            static bytecode_type get_type(const type_expression &type);

            /// The type of the register with the value itself, also if the type is a reference to it.
            static bytecode_type get_value_type(const type_expression &type);

            /// The registers with which a value goes to a function or comes back from it. One in memory has only its address.
            static std::vector<bytecode_type> get_register_types(const type_expression &type);

            /// Whether the values are read as signed integers. A register does not contain that itself.
            static bool is_signed(const type_expression &type);

            /// The number of addresses before the value: 1 for a `ref` and a `ptr`, 2 for a `ptr ptr`, and 0 for the value itself.
            static size_t get_address_level(const type_expression &type);

            /// Whether the caller gives the address where the result must be stored.
            static bool has_result_in_memory(const function_definition &function);

            /// The parameters are in this order: the address for the result, that of `this`, and the ones in the source.
            static function_signature get_signature(const function_definition &function);
    };
} // shade

#endif //SHADE_TYPE_TRANSLATOR_HPP

//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPE_LIST_EMITTER_HPP
#define SHADE_TYPE_LIST_EMITTER_HPP

#include <vector>

namespace shade {
    struct bytecode_program;
    struct type_definition;
    class preserved_definitions;
    class program_structure;

    /// Describes the structs and enums of the source for the host. See /docs/compiler/code-generation/structs-and-references.md#types-in-the-bytecode.
    class type_list_emitter {
        private:
            static void add_struct(const type_definition &type, const preserved_definitions &preserved, bytecode_program &program);
            static void add_enum(const type_definition &type, bytecode_program &program);

            /// Whether the type is a template, or the struct of a lambda, which has no name in the source.
            static bool is_hidden(const type_definition &type);

        public:
            /// In the order in which the program has them.
            static std::vector<type_definition *> get_structs(program_structure &structure);

            static void emit(program_structure &structure, const preserved_definitions &preserved, bytecode_program &program);
    };
} // shade

#endif //SHADE_TYPE_LIST_EMITTER_HPP

//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "large_definitions.hpp"

#include <array>

namespace shade::benchmarks {
    std::span<const large_definition> get_large_definitions() {
        static constexpr std::array definitions = {
            large_definition{
                .name = "functions",
                .begin = "module large {\n",
                .first_part = "func get_0() -> i32 {\nreturn 1;\n}\n",
                .part = "func get_$() -> i32 {\nreturn get_$PREVIOUS();\n}\n",
                .end = "}\n"
            },
            large_definition{
                .name = "variables",
                .begin = "module large {\n",
                .first_part = "i32 value_0 = 1;\n",
                .part = "i32 value_$ = value_$PREVIOUS + 1;\n",
                .end = "}\n"
            },
            large_definition{
                .name = "local variables",
                .begin = "func large() -> i32 {\n",
                .first_part = "i32 value_0 = 1;\n",
                .part = "i32 value_$ = value_$PREVIOUS + 1;\n",
                .end = "return value_0;\n}\n"
            },
            large_definition{
                .name = "fields",
                .begin = "struct large {\n",
                .first_part = "i32 value_0;\n",
                .part = "i32 value_$;\n",
                .end = "}\n"
            },
            large_definition{
                .name = "methods",
                .begin = "struct large {\ni32 value;\n",
                .first_part = "func get_0() -> i32 {\nreturn value;\n}\n",
                .part = "func get_$() -> i32 {\nreturn get_$PREVIOUS();\n}\n",
                .end = "}\n"
            },
            large_definition{
                .name = "enum",
                .begin = "enum large {\n",
                .first_part = "value_0",
                .part = ",\nvalue_$",
                .end = "\n}\n"
            },
            large_definition{
                .name = "overloads",
                .begin = "module large {\n",
                .first_part = "struct part_0 {\ni32 value;\n}\nfunc use(ref part_0 a) {\n}\n",
                .part = "struct part_$ {\ni32 value;\n}\nfunc use(ref part_$ a) {\n}\n",
                .end = "}\n"
            },
            large_definition{
                .name = "structs",
                .begin = "module large {\n",
                .first_part = "struct part_0 {\ni32 value;\n}\n",
                .part = "struct part_$ {\npart_$PREVIOUS inner;\n}\n",
                .end = "}\n"
            }
        };

        return definitions;
    }
} // shade::benchmarks

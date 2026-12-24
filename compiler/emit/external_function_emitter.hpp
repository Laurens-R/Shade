//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_FUNCTION_EMITTER_HPP
#define SHADE_EXTERNAL_FUNCTION_EMITTER_HPP

#include <shared/bytecode/c_signature.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/external_library.hpp>
#include <shared/bytecode/function_signature.hpp>

namespace shade {
    struct attribute_instance;
    struct function_definition;

    /// Describes an external function in the bytecode. See /docs/compiler/code-generation/external-functions.md#in-the-emitter.
    class external_function_emitter {
        private:
            static c_signature get_c_signature(const function_definition &function);
            /// The registers for C. They differ from those of a function of Shade, because C only gets the address of a `ref`.
            static function_signature get_signature(const c_signature &c_signature);
            static external_library get_library(const attribute_instance &attribute);

        public:
            [[nodiscard]] static bool is_c_function(const function_definition &function);

            /// Throws a `compiler_exception` if the function uses a type that is not supported yet.
            [[nodiscard]] static external_function emit(const function_definition &function);
    };
} // shade

#endif //SHADE_EXTERNAL_FUNCTION_EMITTER_HPP

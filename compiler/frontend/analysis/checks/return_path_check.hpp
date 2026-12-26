//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RETURN_PATH_CHECK_HPP
#define SHADE_RETURN_PATH_CHECK_HPP

namespace shade {
    class analysis_context;
    struct function_definition;

    /// Every path of a function with a return type must end with `return` or `exit`. See /docs/language/functions.md#return-type.
    class return_path_check {
        private:
            analysis_context &p_context;

        public:
            explicit return_path_check(analysis_context &context);

            void on_function_end(const function_definition &function);
    };
} // shade

#endif //SHADE_RETURN_PATH_CHECK_HPP

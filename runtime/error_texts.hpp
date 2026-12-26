//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ERROR_TEXTS_HPP
#define SHADE_ERROR_TEXTS_HPP

#include <string_view>

#include <compiler/backend/execution_error.hpp>

namespace shade {
    /// The texts of the errors that the generated code can cause.
    class error_texts {
        public:
            static std::string_view get_text(execution_error_kind kind);
    };
} // shade

#endif //SHADE_ERROR_TEXTS_HPP

//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_CRYPTO_FUNCTIONS_HPP
#define SHADE_CRYPTO_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions of `std::crypto`. See /docs/runtime/standard-library/crypto.md.
    class crypto_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_CRYPTO_FUNCTIONS_HPP

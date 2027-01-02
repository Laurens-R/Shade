//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "standard_library.hpp"

#include "console_input.hpp"
#include "console_output.hpp"
#include "crypto_functions.hpp"
#include "file_functions.hpp"
#include "filesystem_functions.hpp"
#include "hashing_functions.hpp"
#include "math_functions.hpp"
#include "random_functions.hpp"
#include "test_functions.hpp"
#include "time_functions.hpp"

namespace shade {
    void standard_library::add(runtime &runtime) {
        console_input::add(runtime);
        console_output::add(runtime);
        crypto_functions::add(runtime);
        file_functions::add(runtime);
        filesystem_functions::add(runtime);
        hashing_functions::add(runtime);
        math_functions::add(runtime);
        random_functions::add(runtime);
        test_functions::add(runtime);
        time_functions::add(runtime);
    }
} // shade

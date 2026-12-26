//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "../../standard_input.hpp"

#include <cstdio>

#include <fcntl.h>
#include <io.h>

namespace shade {
    void standard_input::read_bytes_unchanged() {
        //otherwise, Windows reads `\r\n` as `\n`, and stops at a byte with the value 26. This only fails if there is no input, and then nothing is read.
        static_cast<void>(_setmode(_fileno(stdin), _O_BINARY));
    }
} // shade

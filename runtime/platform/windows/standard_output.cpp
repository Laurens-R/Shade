//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "../../standard_output.hpp"

#include <cstdio>

#include <fcntl.h>
#include <io.h>

namespace shade {
    void standard_output::write_bytes_unchanged() {
        //otherwise, Windows writes `\r\n` for each `\n`. This only fails if there is no output, and then nothing is written.
        static_cast<void>(_setmode(_fileno(stdout), _O_BINARY));
        static_cast<void>(_setmode(_fileno(stderr), _O_BINARY));
    }
} // shade

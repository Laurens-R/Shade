//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_STANDARD_OUTPUT_HPP
#define SHADE_STANDARD_OUTPUT_HPP

namespace shade {
    /// The standard output and the error output of the process. Each operating system has its own implementation in `platform`. The runtime does not use it itself, because both belong to the host.
    class standard_output {
        public:
            /// From now on, every byte is written as it is, also a new line. See /docs/runtime/strings.md#the-command.
            static void write_bytes_unchanged();
    };
} // shade

#endif //SHADE_STANDARD_OUTPUT_HPP

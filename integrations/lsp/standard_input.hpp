//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_STANDARD_INPUT_HPP
#define SHADE_STANDARD_INPUT_HPP

namespace shade {
    /// The standard input of the process. Each operating system has its own implementation in `platform`.
    class standard_input {
        public:
            /// From now on, every byte is read as it is, also a new line. See /docs/integrations/lsp.md#messages.
            static void read_bytes_unchanged();
    };
} // shade

#endif //SHADE_STANDARD_INPUT_HPP

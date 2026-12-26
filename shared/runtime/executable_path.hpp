//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EXECUTABLE_PATH_HPP
#define SHADE_EXECUTABLE_PATH_HPP

#include <filesystem>

namespace shade {
    /// The file of the program that runs now. Each operating system has its own implementation in `platform`.
    class executable_path {
        public:
            /// The real file, if the program was started through a symbolic link. Empty if it is not known.
            static std::filesystem::path get();
    };
} // shade

#endif //SHADE_EXECUTABLE_PATH_HPP

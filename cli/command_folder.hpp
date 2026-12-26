//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_COMMAND_FOLDER_HPP
#define SHADE_COMMAND_FOLDER_HPP

#include <filesystem>

namespace shade {
    /// The folder of the program that runs now. Each operating system has its own implementation in `platform`. See /docs/compiler/source-loading.md#fixed-folders.
    class command_folder {
        public:
            /// The folder of the real file, if the program was started through a symbolic link. Empty if it is not known.
            static std::filesystem::path get();
    };
} // shade

#endif //SHADE_COMMAND_FOLDER_HPP

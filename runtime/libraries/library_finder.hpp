//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LIBRARY_FINDER_HPP
#define SHADE_LIBRARY_FINDER_HPP

#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "shared_library.hpp"

namespace shade {
    /// Finds and keeps the C libraries of a program. See /docs/runtime/external-functions.md#finding-a-c-function.
    class library_finder {
        private:
            /// A struct, because the iterators of a map cannot be compared if its values are a `std::expected`.
            struct loaded_library {
                std::expected<shared_library, std::string> result;
            };

            std::vector<std::filesystem::path> p_folders;
            /// Also the ones that cannot be loaded, so that each one is only tried once.
            std::map<std::string, loaded_library> p_libraries;

            [[nodiscard]] std::expected<shared_library, std::string> load(const std::string &name) const;

        public:
            /// A relative folder starts at the current folder of the process at this moment.
            void add_folder(const std::filesystem::path &folder);

            /// The library with this name, without the extension of the platform. The error is the text of the operating system.
            [[nodiscard]] const std::expected<shared_library, std::string> &find(const std::string &name);
    };
} // shade

#endif //SHADE_LIBRARY_FINDER_HPP

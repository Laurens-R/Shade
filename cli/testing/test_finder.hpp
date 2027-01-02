//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_FINDER_HPP
#define SHADE_TEST_FINDER_HPP

#include <filesystem>
#include <vector>

namespace shade {
    /// Finds the files with tests. See /docs/runtime/testing.md#which-files.
    class test_finder {
        public:
            /// All source files in the folder and the folders in it, in the order of their paths.
            static std::vector<std::filesystem::path> find_files(const std::filesystem::path &folder);

            /// Whether the file has an attribute `@test`. Also true if it cannot be read, so that the compiler gives the error.
            static bool has_test(const std::filesystem::path &path);
    };
} // shade

#endif //SHADE_TEST_FINDER_HPP

//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_SHARED_LIBRARY_HPP
#define SHADE_SHARED_LIBRARY_HPP

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

namespace shade {
    /// A library of the operating system. Each one has its own implementation in `platform`. See /docs/runtime/external-functions.md#finding-a-c-function.
    class shared_library {
        private:
            void *p_handle = nullptr;

            explicit shared_library(void *handle);

        public:
            shared_library(shared_library &&other) noexcept;
            shared_library &operator=(shared_library &&) = delete;
            shared_library(const shared_library &) = delete;
            shared_library &operator=(const shared_library &) = delete;
            ~shared_library();

            /// Loads this file. The error is the text of the operating system.
            [[nodiscard]] static std::expected<shared_library, std::string> load_file(const std::filesystem::path &path);
            /// Lets the operating system search for the name, which has an extension.
            [[nodiscard]] static std::expected<shared_library, std::string> load_name(const std::string &name);

            /// The address of the function, or 0 if it does not exist.
            [[nodiscard]] uint64_t find_function(const std::string &name) const;
    };
} // shade

#endif //SHADE_SHARED_LIBRARY_HPP

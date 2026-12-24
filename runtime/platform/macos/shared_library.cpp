//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../libraries/shared_library.hpp"

#include <utility>

#include <dlfcn.h>

namespace shade {
    shared_library::shared_library(void *handle) : p_handle(handle) {
    }

    shared_library::shared_library(shared_library &&other) noexcept : p_handle(std::exchange(other.p_handle, nullptr)) {
    }

    shared_library::~shared_library() {
        if (p_handle != nullptr) {
            dlclose(p_handle);
        }
    }

    std::expected<shared_library, std::string> shared_library::load_file(const std::filesystem::path &path) {
        return load_name(path.string());
    }

    std::expected<shared_library, std::string> shared_library::load_name(const std::string &name) {
        if (void *const handle = dlopen(name.c_str(), RTLD_NOW | RTLD_LOCAL)) {
            return shared_library(handle);
        }

        const char *const text = dlerror();

        return std::unexpected(text == nullptr ? "" : text);
    }

    uint64_t shared_library::find_function(const std::string &name) const {
        return reinterpret_cast<uint64_t>(dlsym(p_handle, name.c_str()));
    }
} // shade

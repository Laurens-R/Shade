//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_function_finder.hpp"

#include <format>

#include <shared/platform.hpp>

#include "../host/host_call_guard.hpp"

namespace shade {
    c_function_finder::c_function_finder(runtime &owner) : p_owner(owner) {
    }

    const external_library *c_function_finder::choose_library(const external_function &function) {
        const external_library *general_library = nullptr;

        for (const auto &library : function.libraries) {
            if (library.only_for == current_platform) {
                return &library;
            }

            if (!library.only_for) {
                general_library = &library;
            }
        }

        return general_library;
    }

    bool c_function_finder::report_missing_function(void *context, const uint64_t *, uint64_t *) {
        const auto &missing = *static_cast<const missing_function *>(context);

        return host_call_guard::run(*missing.owner, [&] {
            host_call_guard::fail(*missing.owner, missing.text);
        });
    }

    std::expected<uint64_t, std::string> c_function_finder::find_address(const external_function &function) {
        const auto *const place = choose_library(function);

        if (place == nullptr) {
            return std::unexpected(std::format("The C function `{}` has no library for this platform.", function.declaration.path));
        }

        const auto &library = p_libraries.find(place->library);

        if (!library) {
            return std::unexpected(std::format("The library `{}` cannot be loaded: {}", place->library, library.error()));
        }

        if (const auto address = library->find_function(place->name); address != 0) {
            return address;
        }

        return std::unexpected(std::format("The library `{}` has no function `{}`.", place->library, place->name));
    }

    void c_function_finder::add_folder(const std::filesystem::path &folder) {
        p_libraries.add_folder(folder);
    }

    external_target c_function_finder::find(const external_function &function) {
        const auto address = find_address(function);

        if (address) {
            return c_target{.address = *address};
        }

        auto &missing = p_missing_functions.emplace_back(&p_owner, address.error());

        return host_target{.call = &report_missing_function, .context = &missing};
    }
} // shade

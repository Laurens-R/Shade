//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "command_folder.hpp"

#include <shared/runtime/executable_path.hpp>

namespace shade {
    std::filesystem::path command_folder::get() {
        return executable_path::get().parent_path();
    }
} // shade

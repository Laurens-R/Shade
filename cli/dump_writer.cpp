//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "dump_writer.hpp"

#include <fstream>
#include <ios>

#include <shared/runtime/command_path.hpp>

namespace shade {
    bool dump_writer::write(const std::string_view path, const std::string_view text) {
        std::ofstream file(get_command_path(path), std::ios::binary | std::ios::trunc);
        file.write(text.data(), static_cast<std::streamsize>(text.length()));
        //a full disk can only be noticed here
        file.close();

        return !file.fail();
    }
} // shade

//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "executable_builder.hpp"

#include <string>
#include <system_error>

#include <shared/platform.hpp>
#include <shared/runtime/embedded_program.hpp>

#include "dump_writer.hpp"
#include "temporary_folder.hpp"

namespace shade {
    namespace {
        /// Also if the runtime is read only, the copy can be changed and started by its owner.
        bool copy_runtime(const std::filesystem::path &runtime, const std::filesystem::path &copy) {
            std::error_code error;

            if (!std::filesystem::copy_file(runtime, copy, error)) {
                return false;
            }

            std::filesystem::permissions(copy, std::filesystem::perms::owner_all, std::filesystem::perm_options::add, error);

            return !error;
        }

        std::string_view get_text(const embedded_program_add_error error) {
            return error == embedded_program_add_error::file_cannot_be_signed ? "The file cannot be signed." : dump_writer::error_text;
        }
    }

    std::expected<void, std::string_view> executable_builder::build(const std::filesystem::path &command, const std::filesystem::path &path, const std::span<const std::byte> bytecode) {
        const auto runtime = command.parent_path() / (std::string("shade-run") + std::string(get_properties(current_platform).executable_extension));
        std::error_code error;

        //without a path of the command, the current folder must not be used
        if (command.empty() || !std::filesystem::is_regular_file(runtime, error)) {
            return std::unexpected("The file shade-run is missing next to the command.");
        }

        if (std::filesystem::equivalent(path, command, error) || std::filesystem::equivalent(path, runtime, error)) {
            return std::unexpected("The file is a part of Shade and cannot be replaced.");
        }

        const auto cannot_be_written = std::unexpected(dump_writer::error_text);

        //an empty folder could be replaced otherwise
        if (std::filesystem::is_directory(path, error)) {
            return cannot_be_written;
        }

        //in the same folder, because a file can only be moved in one step on the same disk
        const temporary_folder folder(std::filesystem::absolute(path, error).parent_path());

        if (error || folder.get_path().empty()) {
            return cannot_be_written;
        }

        //the signature contains the name, and Windows uses the extension
        const auto copy = folder.get_path() / path.filename();

        if (!copy_runtime(runtime, copy)) {
            return cannot_be_written;
        }

        if (const auto added = embedded_program::add(copy, bytecode); !added) {
            return std::unexpected(get_text(added.error()));
        }

        std::filesystem::rename(copy, path, error);

        if (error) {
            return cannot_be_written;
        }

        return {};
    }
} // shade

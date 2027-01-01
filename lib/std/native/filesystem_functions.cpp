//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "filesystem_functions.hpp"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include <runtime/owned_array.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "error_report.hpp"
#include "file_error.hpp"
#include "filesystem_operations.hpp"
#include "path_text.hpp"

namespace shade {
    namespace {
        using error_code_reference = reference<uint32_t>;
        using error_text_reference = reference<runtime_string>;

        /// Gives the value, or its zero value after a failure.
        template <typename type>
        type report(runtime &runtime, const error_code_reference &error_code, const error_text_reference &error_text, const std::expected<type, file_error> &result) {
            if (!result) {
                error_report::write(runtime, error_code, error_text, result.error().code, result.error().text);
            }

            if constexpr (!std::is_void_v<type>) {
                return result.value_or(type{});
            }
        }

        /// Throws if the text is null.
        std::expected<std::filesystem::path, file_error> get_path(const runtime_string &text) {
            return path_text::to_checked_path(text.get_text());
        }

        /// For the functions that only work with the text, and ignore a `/` at the end.
        std::filesystem::path get_shortened_path(const runtime_string &text) {
            return filesystem_operations::remove_last_separator(path_text::to_path(text.get_text()));
        }

        runtime_string create_text(runtime &runtime, const std::filesystem::path &path) {
            return runtime.create_string(path_text::get(path));
        }

        /// A path that is null after a failure, and not empty.
        runtime_string report_path(runtime &runtime, const error_code_reference &error_code, const error_text_reference &error_text, const std::expected<std::filesystem::path, file_error> &path) {
            const auto found = report(runtime, error_code, error_text, path);

            return path ? create_text(runtime, found) : nullptr;
        }

        runtime_string join(runtime &runtime, const runtime_string folder, const runtime_string name) {
            return create_text(runtime, path_text::to_path(folder.get_text()) / path_text::to_path(name.get_text()));
        }

        runtime_string parent(runtime &runtime, const runtime_string path) {
            const auto shortened = get_shortened_path(path);

            //C++ gives the root as its own parent
            return create_text(runtime, shortened.has_relative_path() ? shortened.parent_path() : std::filesystem::path());
        }

        runtime_string file_name(runtime &runtime, const runtime_string path) {
            return create_text(runtime, get_shortened_path(path).filename());
        }

        runtime_string extension(runtime &runtime, const runtime_string path) {
            return create_text(runtime, get_shortened_path(path).extension());
        }

        runtime_string find_absolute_path(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            return report_path(runtime, error_code, error_text, get_path(path).and_then(&filesystem_operations::get_absolute));
        }

        runtime_string find_current_folder(runtime &runtime, const error_code_reference error_code, const error_text_reference error_text) {
            std::error_code reason;
            const auto folder = std::filesystem::current_path(reason);

            return report_path(runtime, error_code, error_text, reason ? std::unexpected(file_error::create(reason, "path", ".", "used")) : std::expected<std::filesystem::path, file_error>(folder));
        }

        runtime_string find_temporary_folder(runtime &runtime, const error_code_reference error_code, const error_text_reference error_text) {
            std::error_code reason;
            const auto folder = std::filesystem::temp_directory_path(reason);

            return report_path(runtime, error_code, error_text, reason ? std::unexpected(file_error::create(reason, "path", path_text::get(folder), "used")) : std::expected<std::filesystem::path, file_error>(folder));
        }

        bool exists(const runtime_string path) {
            const auto system_path = get_path(path);
            std::error_code ignored;

            return system_path && std::filesystem::exists(*system_path, ignored);
        }

        file_info find_info(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            return report(runtime, error_code, error_text, get_path(path).and_then(&filesystem_operations::get_info));
        }

        owned_array<runtime_string> list_folder(runtime &runtime, const runtime_string folder, const bool includes_subfolders, const error_code_reference error_code, const error_text_reference error_text) {
            const auto paths = get_path(folder).and_then([&](const std::filesystem::path &path) { return filesystem_operations::list(path, includes_subfolders); });

            if (!paths) {
                error_report::write(runtime, error_code, error_text, paths.error().code, paths.error().text);

                return nullptr;
            }

            std::vector<runtime_string> texts;
            texts.reserve(paths->size());

            for (const auto &path : *paths) {
                texts.push_back(runtime.create_string(path));
            }

            return runtime.create_array<runtime_string>(std::move(texts));
        }

        void make_folder(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_path(path).and_then(&filesystem_operations::create_folder));
        }

        void copy_item(runtime &runtime, const runtime_string from, const runtime_string to, const bool replaces, const error_code_reference error_code, const error_text_reference error_text) {
            const auto result = get_path(from).and_then([&](const std::filesystem::path &source) {
                return get_path(to).and_then([&](const std::filesystem::path &target) { return filesystem_operations::copy(source, target, replaces); });
            });
            report(runtime, error_code, error_text, result);
        }

        void move_item(runtime &runtime, const runtime_string from, const runtime_string to, const bool replaces, const error_code_reference error_code, const error_text_reference error_text) {
            const auto result = get_path(from).and_then([&](const std::filesystem::path &source) {
                return get_path(to).and_then([&](const std::filesystem::path &target) { return filesystem_operations::move(source, target, replaces); });
            });
            report(runtime, error_code, error_text, result);
        }

        void remove_item(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_path(path).and_then(&filesystem_operations::remove));
        }

        void remove_complete_item(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_path(path).and_then(&filesystem_operations::remove_all));
        }
    }

    void filesystem_functions::add(runtime &runtime) {
        runtime.add_optional_enum<file_kind>("std::filesystem::file_kind");
        runtime.add_optional_struct<file_info>("std::filesystem::file_info").field<&file_info::kind>("kind").field<&file_info::size>("size").field<&file_info::changed>("changed");

        runtime.add_optional_function<&join>("std::filesystem::join");
        runtime.add_optional_function<&parent>("std::filesystem::parent");
        runtime.add_optional_function<&file_name>("std::filesystem::file_name");
        runtime.add_optional_function<&extension>("std::filesystem::extension");
        runtime.add_optional_function<&find_absolute_path>("std::filesystem::find_absolute_path");
        runtime.add_optional_function<&find_current_folder>("std::filesystem::find_current_folder");
        runtime.add_optional_function<&find_temporary_folder>("std::filesystem::find_temporary_folder");

        runtime.add_optional_function<&exists>("std::filesystem::exists");
        runtime.add_optional_function<&find_info>("std::filesystem::find_info");
        runtime.add_optional_function<&list_folder>("std::filesystem::list_folder");

        runtime.add_optional_function<&make_folder>("std::filesystem::make_folder");
        runtime.add_optional_function<&copy_item>("std::filesystem::copy_item");
        runtime.add_optional_function<&move_item>("std::filesystem::move_item");
        runtime.add_optional_function<&remove_item>("std::filesystem::remove_item");
        runtime.add_optional_function<&remove_complete_item>("std::filesystem::remove_complete_item");
    }
} // shade

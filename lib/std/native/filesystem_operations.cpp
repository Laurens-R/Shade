//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "filesystem_operations.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <limits>
#include <string_view>
#include <system_error>
#include <utility>

#include "error_codes.hpp"
#include "file_time.hpp"
#include "path_text.hpp"

namespace shade {
    namespace {
        namespace fs = std::filesystem;
        using result = filesystem_operations::result;

        std::unexpected<file_error> fail(const std::error_code &reason, const fs::path &path, const std::string_view action) {
            return std::unexpected(file_error::create(reason, "path", path_text::get(path), action));
        }

        std::unexpected<file_error> fail(const uint32_t code, const fs::path &path, const std::string_view problem) {
            return std::unexpected(file_error{code, std::format("The path `{}` {}.", path_text::get(path), problem)});
        }

        std::unexpected<file_error> fail_inside_itself(const fs::path &folder) {
            return fail(error_codes::filesystem::inside_itself, folder, "leads to a folder that would be put inside itself");
        }

        result check(const std::error_code &reason, const fs::path &path, const std::string_view action) {
            if (reason) {
                return fail(reason, path, action);
            }

            return {};
        }

        /// What is at the path. Fails if there is nothing.
        std::expected<fs::file_status, file_error> find(const fs::path &path, const bool follows_link) {
            std::error_code reason;
            const auto status = follows_link ? fs::status(path, reason) : fs::symlink_status(path, reason);

            if (path.empty() || status.type() == fs::file_type::not_found) {
                //the reason can also be that a folder in the path is a file
                return fail(reason ? reason : std::make_error_code(std::errc::no_such_file_or_directory), path, "used");
            }

            if (!fs::status_known(status)) {
                return fail(reason, path, "used");
            }

            return status;
        }

        /// Whether the place is the folder or somewhere in it. The place does not have to exist.
        bool is_inside(const fs::path &place, const fs::path &folder) {
            std::error_code ignored;
            auto path = fs::weakly_canonical(fs::absolute(place, ignored), ignored);

            //the disk compares them, because a text can be different for the same folder
            while (!fs::equivalent(path, folder, ignored)) {
                auto parent = path.parent_path();

                if (parent == path) {
                    return false;
                }

                path = std::move(parent);
            }

            return true;
        }

        /// Whether both paths are the same name on the disk, for example with other capitals. Both must exist.
        bool is_same_name(const fs::path &from, const fs::file_status &from_status, const fs::path &to, const fs::file_status &to_status) {
            //two links that lead to the same file are not the same
            if (fs::is_symlink(from_status) || fs::is_symlink(to_status)) {
                return false;
            }

            std::error_code ignored;

            //a file can have several names, and then it is not known whether these are the same one
            return fs::equivalent(from, to, ignored) && (fs::is_directory(from_status) || fs::hard_link_count(from, ignored) == 1);
        }

        /// The time in UTC, or the nearest one that fits.
        timestamp get_timestamp(const fs::file_time_type time) {
            using std::chrono::duration_cast;
            using std::chrono::nanoseconds;
            using std::chrono::seconds;

            const auto system_time = file_time::to_system_time(time).time_since_epoch();
            constexpr auto last = nanoseconds(std::numeric_limits<int64_t>::max());
            constexpr auto first = nanoseconds(std::numeric_limits<int64_t>::min());
            const auto whole_seconds = std::chrono::floor<seconds>(system_time);

            if (whole_seconds >= duration_cast<seconds>(last)) {
                return {last.count()};
            }

            if (whole_seconds < duration_cast<seconds>(first)) {
                return {first.count()};
            }

            return {static_cast<int64_t>(duration_cast<nanoseconds>(system_time).count())};
        }

        template <typename iterator>
        std::expected<std::vector<fs::path>, file_error> collect(const fs::path &folder) {
            std::vector<fs::path> paths;
            std::error_code reason;

            for (iterator position(folder, reason); !reason && position != iterator(); position.increment(reason)) {
                paths.push_back(position->path());
            }

            if (reason) {
                return fail(reason, folder, "listed");
            }

            return paths;
        }

        /// Copies a file or folder. The sources are the folders that are being copied already, from the outside to the inside.
        result copy_item(const fs::path &from, const fs::path &to, const bool replaces, std::vector<fs::path> &sources) {
            const auto status = find(from, true);

            if (!status) {
                return std::unexpected(status.error());
            }

            std::error_code reason;
            const auto target = fs::status(to, reason);

            if (fs::is_regular_file(*status)) {
                if (fs::is_directory(target)) {
                    return fail(error_codes::is_a_folder, to, "leads to a folder");
                }

                fs::copy_file(from, to, replaces ? fs::copy_options::overwrite_existing : fs::copy_options::none, reason);

                return check(reason, to, "written");
            }

            if (!fs::is_directory(*status)) {
                return fail(error_codes::other, from, "is not a file or a folder, so it cannot be copied");
            }

            //only the first folder and links can lead to a folder around this one
            if (const bool is_link = fs::is_symlink(from, reason); is_link || sources.empty()) {
                const bool is_copied_already = std::ranges::any_of(sources, [&](const fs::path &source) { return fs::equivalent(source, from, reason); });

                if (is_copied_already || is_inside(to, from) || (is_link && is_inside(fs::absolute(from, reason).parent_path(), from))) {
                    return fail_inside_itself(from);
                }
            }

            if (fs::exists(target) && !fs::is_directory(target)) {
                return fail(error_codes::not_a_folder, to, "does not lead to a folder");
            }

            reason.clear();
            fs::create_directory(to, reason);

            if (reason) {
                return fail(reason, to, "made");
            }

            const auto paths = collect<fs::directory_iterator>(from);

            if (!paths) {
                return std::unexpected(paths.error());
            }

            sources.push_back(from);

            for (const auto &path : *paths) {
                if (auto copied = copy_item(path, to / path.filename(), replaces, sources); !copied) {
                    return copied;
                }
            }

            sources.pop_back();

            return {};
        }
    }

    filesystem_operations::path filesystem_operations::remove_last_separator(path path) {
        while (path.has_relative_path() && !path.has_filename()) {
            path = path.parent_path();
        }

        return path;
    }

    std::expected<filesystem_operations::path, file_error> filesystem_operations::get_absolute(const path &path) {
        std::error_code reason;

        if (path.empty()) {
            return fail(std::make_error_code(std::errc::no_such_file_or_directory), path, "used");
        }

        const auto absolute = fs::absolute(path, reason);

        if (reason) {
            return fail(reason, path, "used");
        }

        return absolute.lexically_normal();
    }

    std::expected<file_info, file_error> filesystem_operations::get_info(const path &path) {
        const auto status = find(path, true);

        if (!status) {
            return std::unexpected(status.error());
        }

        file_info info = {.kind = fs::is_regular_file(*status) ? file_kind::file : fs::is_directory(*status) ? file_kind::folder : file_kind::other};
        std::error_code reason;

        if (info.kind == file_kind::file) {
            info.size = fs::file_size(path, reason);

            if (reason) {
                return fail(reason, path, "used");
            }
        }

        const auto time = fs::last_write_time(path, reason);

        if (reason) {
            return fail(reason, path, "used");
        }

        info.changed = get_timestamp(time);

        return info;
    }

    std::expected<std::vector<std::string>, file_error> filesystem_operations::list(const path &folder, const bool includes_subfolders) {
        if (const auto status = find(folder, true); !status) {
            return std::unexpected(status.error());
        } else if (!fs::is_directory(*status)) {
            return fail(error_codes::not_a_folder, folder, "does not lead to a folder");
        }

        //neither of these looks behind a link
        const auto paths = includes_subfolders ? collect<fs::recursive_directory_iterator>(folder) : collect<fs::directory_iterator>(folder);

        if (!paths) {
            return std::unexpected(paths.error());
        }

        std::vector<std::string> texts;
        texts.reserve(paths->size());
        std::ranges::transform(*paths, std::back_inserter(texts), path_text::get);
        std::ranges::sort(texts);

        return texts;
    }

    filesystem_operations::result filesystem_operations::create_folder(const path &path) {
        const auto folder = remove_last_separator(path);

        if (const auto status = find(folder, true)) {
            return fs::is_directory(*status) ? result() : fail(error_codes::already_exists, folder, "exists already, and is not a folder");
        } else if (folder.empty()) {
            return std::unexpected(status.error());
        }

        std::error_code reason;
        fs::create_directories(folder, reason);

        return check(reason, folder, "made");
    }

    filesystem_operations::result filesystem_operations::copy(const path &from, const path &to, const bool replaces) {
        const auto source = remove_last_separator(from);
        const auto target = remove_last_separator(to);

        if (const auto status = find(source, true); !status) {
            return std::unexpected(status.error());
        }

        std::error_code ignored;
        const auto existing = find(target, false);

        if (existing ? !replaces || fs::equivalent(source, target, ignored) : false) {
            return fail(error_codes::already_exists, target, "exists already");
        }

        if (target.empty()) {
            return std::unexpected(existing.error());
        }

        std::vector<path> sources;

        return copy_item(source, target, replaces, sources);
    }

    filesystem_operations::result filesystem_operations::move(const path &from, const path &to, const bool replaces) {
        const auto source = remove_last_separator(from);
        const auto target = remove_last_separator(to);
        const auto status = find(source, false);

        if (!status) {
            return std::unexpected(status.error());
        }

        const auto existing = find(target, false);

        if (target.empty()) {
            return std::unexpected(existing.error());
        }

        const bool is_same = existing && is_same_name(source, *status, target, *existing);

        if (existing && !is_same) {
            if (!replaces) {
                return fail(error_codes::already_exists, target, "exists already");
            }

            if (fs::is_directory(*existing)) {
                return fail(error_codes::is_a_folder, target, "leads to a folder");
            }

            if (fs::is_directory(*status)) {
                return fail(error_codes::not_a_folder, target, "does not lead to a folder");
            }
        }

        if (!is_same && fs::is_directory(*status) && is_inside(target, source)) {
            return fail_inside_itself(source);
        }

        std::error_code reason;
        fs::rename(source, target, reason);

        return check(reason, target, "used");
    }

    filesystem_operations::result filesystem_operations::remove(const path &path) {
        const auto item = remove_last_separator(path);

        if (const auto status = find(item, false); !status) {
            return std::unexpected(status.error());
        }

        std::error_code reason;
        fs::remove(item, reason);

        return check(reason, item, "removed");
    }

    filesystem_operations::result filesystem_operations::remove_all(const path &path) {
        auto item = remove_last_separator(path);

        //`link/.` would also be the folder behind the link
        while (item.filename() == "." && item.has_parent_path()) {
            item = remove_last_separator(item.parent_path());
        }

        if (item.empty()) {
            return std::unexpected(find(item, false).error());
        }

        std::error_code reason;
        fs::remove_all(item, reason);

        //the C++ library of macOS skips a folder that it cannot open, and then only says that the one around it is not empty
        if (reason == std::errc::directory_not_empty) {
            if (const auto paths = collect<fs::recursive_directory_iterator>(item); !paths) {
                return std::unexpected(paths.error());
            }
        }

        return check(reason, item, "removed");
    }
} // shade

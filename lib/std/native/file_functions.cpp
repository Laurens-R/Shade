//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "file_functions.hpp"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <runtime/array.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "error_report.hpp"
#include "open_file.hpp"
#include "open_file_list.hpp"

namespace shade {
    namespace {
        using error_code_reference = reference<uint32_t>;
        using error_text_reference = reference<runtime_string>;

        void report(runtime &runtime, const error_code_reference &error_code, const error_text_reference &error_text, const file_error &error) {
            error_report::write(runtime, error_code, error_text, error.code, error.text);
        }

        void report(runtime &runtime, const error_code_reference &error_code, const error_text_reference &error_text, const std::expected<void, file_error> &result) {
            if (!result) {
                report(runtime, error_code, error_text, result.error());
            }
        }

        uint64_t report(runtime &runtime, const error_code_reference &error_code, const error_text_reference &error_text, const std::expected<uint64_t, file_error> &result) {
            if (!result) {
                report(runtime, error_code, error_text, result.error());
            }

            return result.value_or(0);
        }

        open_file &get_file(runtime &runtime, const uint64_t number) {
            return runtime.get_host_data<open_file_list>().get(number);
        }

        /// Throws if the array is null.
        std::string_view get_bytes(const array<const uint8_t> &bytes) {
            return {reinterpret_cast<const char *>(bytes.get()), bytes.get_length()};
        }

        std::expected<std::string, file_error> read_complete_file(const runtime_string &path) {
            return open_file::open(path.get_text(), open_mode::read).and_then([](open_file file) { return file.read_all(); });
        }

        std::expected<void, file_error> write_complete_file(const runtime_string &path, const std::string_view bytes, const open_mode mode) {
            //the last bytes are often only written by closing the file
            return open_file::open(path.get_text(), mode).and_then([&](open_file file) {
                return file.write(bytes).and_then([&] { return file.close(); });
            });
        }

        runtime_string read_text_file(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            const auto contents = read_complete_file(path);

            if (!contents) {
                report(runtime, error_code, error_text, contents.error());

                return nullptr;
            }

            return runtime.create_string(*contents);
        }

        owned_array<uint8_t> read_byte_file(runtime &runtime, const runtime_string path, const error_code_reference error_code, const error_text_reference error_text) {
            const auto contents = read_complete_file(path);

            if (!contents) {
                report(runtime, error_code, error_text, contents.error());

                return nullptr;
            }

            auto bytes = runtime.create_array<uint8_t>(contents->length());
            std::ranges::copy(*contents, bytes.begin());

            return bytes;
        }

        void write_text_file(runtime &runtime, const runtime_string path, const runtime_string text, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, write_complete_file(path, text.get_text(), open_mode::write));
        }

        void write_byte_file(runtime &runtime, const runtime_string path, const array<const uint8_t> bytes, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, write_complete_file(path, get_bytes(bytes), open_mode::write));
        }

        void append_text_file(runtime &runtime, const runtime_string path, const runtime_string text, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, write_complete_file(path, text.get_text(), open_mode::append));
        }

        uint64_t open(runtime &runtime, const runtime_string path, const open_mode mode, const error_code_reference error_code, const error_text_reference error_text) {
            auto file = open_file::open(path.get_text(), mode);

            if (!file) {
                report(runtime, error_code, error_text, file.error());

                return 0;
            }

            return runtime.get_host_data<open_file_list>().add(std::move(*file));
        }

        void close(runtime &runtime, const uint64_t number, const error_code_reference error_code, const error_text_reference error_text) {
            if (auto file = runtime.get_host_data<open_file_list>().remove(number)) {
                report(runtime, error_code, error_text, file->close());
            }
        }

        /// For the destructor, which cannot report a failure.
        void release(runtime &runtime, const uint64_t number) {
            static_cast<void>(runtime.get_host_data<open_file_list>().remove(number));
        }

        uint64_t read(runtime &runtime, const uint64_t number, const array<uint8_t> buffer, const error_code_reference error_code, const error_text_reference error_text) {
            std::optional<file_error> error;
            const auto count = get_file(runtime, number).read({reinterpret_cast<char *>(buffer.get()), buffer.get_length()}, error);

            if (error) {
                report(runtime, error_code, error_text, *error);
            }

            return count;
        }

        runtime_string read_line(runtime &runtime, const uint64_t number, const error_code_reference error_code, const error_text_reference error_text) {
            const auto line = get_file(runtime, number).read_line();

            if (!line) {
                report(runtime, error_code, error_text, line.error());

                return nullptr;
            }

            return *line ? runtime.create_string(**line) : nullptr;
        }

        void write_bytes(runtime &runtime, const uint64_t number, const array<const uint8_t> bytes, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_file(runtime, number).write(get_bytes(bytes)));
        }

        void write_text(runtime &runtime, const uint64_t number, const runtime_string text, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_file(runtime, number).write(text.get_text()));
        }

        void seek(runtime &runtime, const uint64_t number, const int64_t offset, const seek_origin origin, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_file(runtime, number).seek(offset, origin));
        }

        uint64_t get_file_position(runtime &runtime, const uint64_t number, const error_code_reference error_code, const error_text_reference error_text) {
            return report(runtime, error_code, error_text, get_file(runtime, number).get_position());
        }

        uint64_t get_file_size(runtime &runtime, const uint64_t number, const error_code_reference error_code, const error_text_reference error_text) {
            return report(runtime, error_code, error_text, get_file(runtime, number).get_size());
        }

        void flush(runtime &runtime, const uint64_t number, const error_code_reference error_code, const error_text_reference error_text) {
            report(runtime, error_code, error_text, get_file(runtime, number).flush());
        }
    }

    void file_functions::add(runtime &runtime) {
        runtime.add_optional_enum<open_mode>("std::files::open_mode");
        runtime.add_optional_enum<seek_origin>("std::files::seek_origin");

        runtime.add_optional_function<&read_text_file>("std::files::read_text_file");
        runtime.add_optional_function<&read_byte_file>("std::files::read_byte_file");
        runtime.add_optional_function<&write_text_file>("std::files::write_text_file");
        runtime.add_optional_function<&write_byte_file>("std::files::write_byte_file");
        runtime.add_optional_function<&append_text_file>("std::files::append_text_file");

        runtime.add_optional_function<&open>("std::files::open_file");
        runtime.add_optional_function<&close>("std::files::close_file");
        runtime.add_optional_function<&release>("std::files::release_file");
        runtime.add_optional_function<&read>("std::files::read_from_file");
        runtime.add_optional_function<&read_line>("std::files::read_line_from_file");
        runtime.add_optional_function<&write_bytes>("std::files::write_to_file");
        runtime.add_optional_function<&write_text>("std::files::write_to_file");
        runtime.add_optional_function<&seek>("std::files::seek_in_file");
        runtime.add_optional_function<&get_file_position>("std::files::get_file_position");
        runtime.add_optional_function<&get_file_size>("std::files::get_file_size");
        runtime.add_optional_function<&flush>("std::files::flush_file");
    }
} // shade

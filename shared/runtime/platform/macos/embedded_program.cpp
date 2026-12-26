//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "../../embedded_program.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <istream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

#include <crt_externs.h>
#include <fcntl.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach/machine.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <shared/limits.hpp>

namespace shade {
    namespace {
        constexpr std::array end_text = {'S', 'H', 'A', 'D', 'E', 'E', 'N', 'D'};

        /// What comes directly after the bytecode, as it is in the file.
        struct bytecode_end {
            uint64_t bytecode_size = 0;
            std::array<char, end_text.size()> text = end_text;
        };

        /// A signature starts at a multiple of this. If the bytecode ends there too, `codesign` adds nothing between them.
        constexpr uint64_t signature_alignment = 16;
        /// The largest page of the processors of macOS. The size of a segment in memory is a multiple of it.
        constexpr uint64_t segment_alignment = 16 * limits::kibibyte;

        static_assert(sizeof(bytecode_end) == signature_alignment, "The end of the bytecode must be 16 bytes.");
        static_assert(std::endian::native == std::endian::little, "The size in the file has the lowest byte first.");

        /// The processor that this program was built for.
#if defined(__aarch64__)
        constexpr cpu_type_t current_processor = CPU_TYPE_ARM64;
#elif defined(__x86_64__)
        constexpr cpu_type_t current_processor = CPU_TYPE_X86_64;
#else
#error "There is no executable of macOS for this processor."
#endif

        /// The executable for one processor. That is the complete file, or a part of a universal one.
        struct executable_part {
            uint64_t offset = 0;
            uint64_t size = 0;
        };

        /// The parts of the headers that matter for the bytecode. Every place is relative to the start of the executable.
        struct executable_layout {
            /// Where the signature starts, or the end of the executable if there is none.
            uint64_t content_end = 0;
            bool is_signed = false;
            segment_command_64 last_segment{};
            /// Where the description of the last segment is.
            uint64_t last_segment_offset = 0;
        };

        /// Returns nothing if the file ends too early.
        template<typename stored>
        std::optional<stored> read_value(std::istream &file, const uint64_t offset) {
            static_assert(std::is_trivially_copyable_v<stored>);
            stored value{};
            file.seekg(static_cast<std::streamoff>(offset));
            file.read(reinterpret_cast<char *>(&value), sizeof(stored));

            return file ? std::optional(value) : std::nullopt;
        }

        uint64_t get_size(std::istream &file) {
            file.seekg(0, std::ios::end);

            return static_cast<uint64_t>(file.tellg());
        }

        /// Whether the file starts as an executable of macOS, for any processor or for several.
        bool has_executable_start(std::istream &file) {
            constexpr std::array starts = {MH_MAGIC, MH_CIGAM, MH_MAGIC_64, MH_CIGAM_64, FAT_MAGIC, FAT_CIGAM, FAT_MAGIC_64, FAT_CIGAM_64};
            const auto start = read_value<uint32_t>(file, 0);

            return start && std::ranges::contains(starts, *start);
        }

        /// Finds the part for this processor in a universal file. The description is `fat_arch` or `fat_arch_64`, in which the highest byte of each number comes first. Returns nothing if there is no such part, or if it is not complete.
        template<typename description>
        std::optional<executable_part> find_part(std::istream &file, const uint64_t file_size, const uint32_t count) {
            for (uint64_t index = 0; index < count; index++) {
                const auto part = read_value<description>(file, sizeof(fat_header) + index * sizeof(description));

                if (!part) {
                    return std::nullopt;
                }

                if (std::byteswap(part->cputype) != current_processor) {
                    continue;
                }

                const uint64_t offset = std::byteswap(part->offset);
                const uint64_t size = std::byteswap(part->size);

                return offset <= file_size && size <= file_size - offset ? std::optional(executable_part{.offset = offset, .size = size}) : std::nullopt;
            }

            return std::nullopt;
        }

        /// Returns the complete file if it is not a universal one.
        std::optional<executable_part> find_part(std::istream &file) {
            const auto file_size = get_size(file);
            const auto header = read_value<fat_header>(file, 0);

            if (!header) {
                return std::nullopt;
            }

            const uint32_t count = std::byteswap(header->nfat_arch);

            switch (std::byteswap(header->magic)) {
                case FAT_MAGIC:
                    return find_part<fat_arch>(file, file_size, count);
                case FAT_MAGIC_64:
                    return find_part<fat_arch_64>(file, file_size, count);
                default:
                    return executable_part{.offset = 0, .size = file_size};
            }
        }

        /// Returns nothing if this is not a complete executable for one 64-bit processor.
        std::optional<executable_layout> read_layout(std::istream &file, const executable_part &part) {
            const auto header = read_value<mach_header_64>(file, part.offset);

            if (!header || header->magic != MH_MAGIC_64) {
                return std::nullopt;
            }

            executable_layout layout{.content_end = part.size};
            uint64_t offset = sizeof(mach_header_64);
            const uint64_t commands_end = offset + header->sizeofcmds;

            if (commands_end > part.size) {
                return std::nullopt;
            }

            for (uint32_t index = 0; index < header->ncmds; index++) {
                const auto command = read_value<load_command>(file, part.offset + offset);

                if (!command || command->cmdsize < sizeof(load_command) || command->cmdsize > commands_end - offset) {
                    return std::nullopt;
                }

                if (command->cmd == LC_SEGMENT_64) {
                    const auto segment = read_value<segment_command_64>(file, part.offset + offset);

                    if (!segment || command->cmdsize < sizeof(segment_command_64)) {
                        return std::nullopt;
                    }

                    layout.last_segment = *segment;
                    layout.last_segment_offset = offset;
                } else if (command->cmd == LC_CODE_SIGNATURE) {
                    const auto signature = read_value<linkedit_data_command>(file, part.offset + offset);

                    if (!signature || command->cmdsize < sizeof(linkedit_data_command) || uint64_t{signature->dataoff} + signature->datasize > part.size) {
                        return std::nullopt;
                    }

                    layout.content_end = signature->dataoff;
                    layout.is_signed = true;
                }

                offset += command->cmdsize;
            }

            const auto &segment = layout.last_segment;
            const std::string_view segment_name(segment.segname, strnlen(segment.segname, sizeof(segment.segname)));

            if (segment_name != SEG_LINKEDIT || segment.fileoff > layout.content_end || segment.filesize > part.size - segment.fileoff) {
                return std::nullopt;
            }

            return layout;
        }

        /// The same for a file that is not a universal one.
        std::optional<executable_layout> read_layout(std::istream &file) {
            return read_layout(file, {.offset = 0, .size = get_size(file)});
        }

        /// Runs `codesign` without its output, and returns whether it succeeded.
        bool run_codesign(const std::initializer_list<std::string_view> options, const std::filesystem::path &executable) {
            std::vector<std::string> arguments = {"/usr/bin/codesign"};
            arguments.insert(arguments.end(), options.begin(), options.end());
            //a relative path could start with `-`, and would be an option then
            std::error_code error;
            arguments.push_back(std::filesystem::absolute(executable, error).string());

            if (error) {
                return false;
            }

            std::vector<char *> argument_addresses;

            for (auto &argument : arguments) {
                argument_addresses.push_back(argument.data());
            }

            argument_addresses.push_back(nullptr);
            posix_spawn_file_actions_t file_actions;

            if (posix_spawn_file_actions_init(&file_actions) != 0) {
                return false;
            }

            pid_t process = 0;
            const bool is_started = posix_spawn_file_actions_addopen(&file_actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0) == 0
                && posix_spawn_file_actions_addopen(&file_actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0) == 0
                && posix_spawn_file_actions_addopen(&file_actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0) == 0
                && posix_spawn(&process, argument_addresses.front(), &file_actions, nullptr, argument_addresses.data(), *_NSGetEnviron()) == 0;
            posix_spawn_file_actions_destroy(&file_actions);

            if (!is_started) {
                return false;
            }

            int status = 0;
            pid_t ended_process = waitpid(process, &status, 0);

            //a signal of the host can interrupt the waiting
            while (ended_process == -1 && errno == EINTR) {
                ended_process = waitpid(process, &status, 0);
            }

            return ended_process == process && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        }

        /// Makes the last segment of a file without a signature larger, and puts the bytecode in it. Returns whether everything has been written.
        bool write_bytecode(const std::filesystem::path &executable, const std::span<const std::byte> bytecode) {
            std::fstream file(executable, std::ios::binary | std::ios::in | std::ios::out);
            const auto layout = read_layout(file);

            if (!layout) {
                return false;
            }

            constexpr std::array<char, signature_alignment> zeros{};
            const uint64_t padding_size = (signature_alignment - (layout->content_end + bytecode.size()) % signature_alignment) % signature_alignment;
            const bytecode_end end{.bytecode_size = bytecode.size()};

            file.seekp(static_cast<std::streamoff>(layout->content_end));
            file.write(zeros.data(), static_cast<std::streamsize>(padding_size));
            file.write(reinterpret_cast<const char *>(bytecode.data()), static_cast<std::streamsize>(bytecode.size()));
            file.write(reinterpret_cast<const char *>(&end), sizeof(end));

            auto segment = layout->last_segment;
            segment.filesize = layout->content_end + padding_size + bytecode.size() + sizeof(end) - segment.fileoff;
            const uint64_t page_count = (segment.filesize + segment_alignment - 1) / segment_alignment;
            segment.vmsize = std::max(segment.vmsize, page_count * segment_alignment);

            file.seekp(static_cast<std::streamoff>(layout->last_segment_offset));
            file.write(reinterpret_cast<const char *>(&segment), sizeof(segment));
            //a full disk can only be noticed here
            file.close();

            return !file.fail();
        }
    }

    std::expected<void, embedded_program_add_error> embedded_program::add(const std::filesystem::path &executable, const std::span<const std::byte> bytecode) {
        //`codesign` replaces the file, so it would also change one that cannot be written
        std::fstream file(executable, std::ios::binary | std::ios::in | std::ios::out);
        const auto layout = read_layout(file);
        file.close();

        if (!layout) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_written);
        }

        if (layout->is_signed && !run_codesign({"--remove-signature"}, executable)) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_signed);
        }

        if (!write_bytecode(executable, bytecode)) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_written);
        }

        //without an identifier, `codesign` would add a number to the name of the file
        const auto identifier = executable.filename().string();

        //`-` is a signature without an identity
        if (!run_codesign({"--sign", "-", "--identifier", identifier}, executable)) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_signed);
        }

        return {};
    }

    std::expected<std::optional<std::vector<std::byte>>, embedded_program_find_error> embedded_program::find(const std::filesystem::path &executable) {
        std::error_code error;
        std::ifstream file(executable, std::ios::binary);

        //a folder can be opened, but not read
        if (!file || !std::filesystem::is_regular_file(executable, error)) {
            return std::unexpected(embedded_program_find_error::file_cannot_be_read);
        }

        if (!has_executable_start(file)) {
            return std::nullopt;
        }

        //the bytecode could be there, so this must not be the same as a file without it
        const auto part = find_part(file);
        const auto layout = part ? read_layout(file, *part) : std::nullopt;

        if (!layout) {
            return std::unexpected(embedded_program_find_error::bytecode_is_damaged);
        }

        if (layout->content_end - layout->last_segment.fileoff < sizeof(bytecode_end)) {
            return std::nullopt;
        }

        const uint64_t bytecode_end_offset = layout->content_end - sizeof(bytecode_end);
        const auto end = read_value<bytecode_end>(file, part->offset + bytecode_end_offset);

        if (!end) {
            return std::unexpected(embedded_program_find_error::file_cannot_be_read);
        }

        if (end->text != end_text) {
            return std::nullopt;
        }

        if (end->bytecode_size > bytecode_end_offset - layout->last_segment.fileoff) {
            return std::unexpected(embedded_program_find_error::bytecode_is_damaged);
        }

        std::vector<std::byte> bytecode(end->bytecode_size);
        file.seekg(static_cast<std::streamoff>(part->offset + bytecode_end_offset - end->bytecode_size));
        file.read(reinterpret_cast<char *>(bytecode.data()), static_cast<std::streamsize>(bytecode.size()));

        if (!file) {
            return std::unexpected(embedded_program_find_error::file_cannot_be_read);
        }

        return bytecode;
    }
} // shade

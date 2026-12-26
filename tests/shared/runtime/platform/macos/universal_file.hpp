//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TESTS_UNIVERSAL_FILE_HPP
#define SHADE_TESTS_UNIVERSAL_FILE_HPP

#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <type_traits>

#include <gtest/gtest.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach/machine.h>

/// Joins an executable with a part for another processor, as `lipo` does. That tool only exists with the developer tools. The part is `fat_arch` or `fat_arch_64`.
template<typename part>
class universal_file {
    private:
        /// Every part starts at a multiple of the largest page.
        static constexpr uint32_t alignment_power = 14;
        static constexpr uint32_t alignment = 1 << alignment_power;

        template<typename number>
        static number swap(const number value) {
            return std::byteswap(value);
        }

        template<typename stored>
        static void write_value(std::ostream &file, const stored &value) {
            file.write(reinterpret_cast<const char *>(&value), sizeof(stored));
        }

        static part create_part(const int32_t processor, const int32_t kind, const uint64_t offset, const uint64_t size) {
            using number = decltype(part::offset);
            part result{};
            result.cputype = swap(processor);
            result.cpusubtype = swap(kind);
            result.offset = swap(static_cast<number>(offset));
            result.size = swap(static_cast<number>(size));
            result.align = swap(alignment_power);

            return result;
        }

    public:
        /// The part for this processor is described last, and is first in the file, so that its place and its end are not those of the file. Without it, only the other one is there.
        static void write(const std::filesystem::path &executable, const std::filesystem::path &path, const bool has_this_processor = true) {
            std::ifstream source(executable, std::ios::binary);
            const std::string contents(std::istreambuf_iterator(source), {});
            const auto header = *reinterpret_cast<const mach_header_64 *>(contents.data());
            const int32_t other_processor = header.cputype == CPU_TYPE_ARM64 ? CPU_TYPE_X86_64 : CPU_TYPE_ARM64;
            const std::string other_contents(100, 'x');
            const uint64_t other_offset = alignment + (contents.size() + alignment - 1) / alignment * alignment;

            std::ofstream file(path, std::ios::binary);
            write_value(file, fat_header{.magic = swap(std::is_same_v<part, fat_arch> ? FAT_MAGIC : FAT_MAGIC_64), .nfat_arch = swap(has_this_processor ? 2U : 1U)});
            write_value(file, create_part(other_processor, 0, other_offset, other_contents.size()));

            if (has_this_processor) {
                write_value(file, create_part(header.cputype, header.cpusubtype, alignment, contents.size()));
            }

            file.seekp(alignment);
            file << contents;
            file.seekp(static_cast<std::streamoff>(other_offset));
            file << other_contents;
            file.close();
            ASSERT_FALSE(file.fail());
            std::filesystem::permissions(path, std::filesystem::perms::owner_all);
        }
};

#endif //SHADE_TESTS_UNIVERSAL_FILE_HPP

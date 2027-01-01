//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FILE_TIME_HPP
#define SHADE_FILE_TIME_HPP

#include <chrono>
#include <filesystem>

namespace shade {
    /// The time of a file. Each C++ library has its own function to convert it, so each operating system has its own implementation in `platform`. See /docs/runtime/standard-library/filesystem.md#in-c.
    class file_time {
        public:
            [[nodiscard]] static std::chrono::sys_time<std::filesystem::file_time_type::duration> to_system_time(std::filesystem::file_time_type time);
    };
} // shade

#endif //SHADE_FILE_TIME_HPP

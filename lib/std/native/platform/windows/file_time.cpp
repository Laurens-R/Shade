//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../../file_time.hpp"

namespace shade {
    std::chrono::sys_time<std::filesystem::file_time_type::duration> file_time::to_system_time(const std::filesystem::file_time_type time) {
        return std::chrono::clock_cast<std::chrono::system_clock>(time);
    }
} // shade

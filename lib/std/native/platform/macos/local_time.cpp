//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../../local_time.hpp"

#include <cerrno>
#include <ctime>
#include <system_error>

namespace shade {
    int32_t local_time::get_offset(const int64_t seconds) {
        const time_t moment = seconds;
        tm local = {};

        if (localtime_r(&moment, &local) == nullptr) {
            throw std::system_error(errno, std::generic_category(), "The local time cannot be read");
        }

        return static_cast<int32_t>(local.tm_gmtoff);
    }
} // shade

//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../host/type_name.hpp"

#include <cstdlib>
#include <memory>

#include <cxxabi.h>

namespace shade {
    std::string get_type_name(const std::type_index type) {
        int status = 0;
        const std::unique_ptr<char, decltype(&std::free)> name(abi::__cxa_demangle(type.name(), nullptr, nullptr, &status), &std::free);

        return name == nullptr ? type.name() : name.get();
    }
} // shade

//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../../console_reader.hpp"

#include <iostream>

namespace shade {
    std::istream &console_reader::get_input() {
        return std::cin;
    }
} // shade

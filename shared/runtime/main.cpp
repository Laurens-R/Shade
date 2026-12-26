//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <iostream>
#include <string_view>
#include <vector>

#include "executable_path.hpp"
#include "runtime_command.hpp"

int main(const int argument_count, const char *const *const arguments) {
    //the first one is the name of the program
    const std::vector<std::string_view> values(arguments + (argument_count > 0 ? 1 : 0), arguments + argument_count);

    return shade::runtime_command::run(shade::executable_path::get(), values, std::cerr);
}

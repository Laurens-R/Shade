//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <iostream>
#include <string_view>
#include <vector>

#include "command.hpp"

int main(const int argument_count, const char *const *const arguments) {
    //the first one is the name of the command
    const std::vector<std::string_view> values(arguments + (argument_count > 0 ? 1 : 0), arguments + argument_count);

    return shade::command::run(values, std::cout, std::cerr);
}

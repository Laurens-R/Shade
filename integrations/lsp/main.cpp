//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <iostream>

#include <runtime/standard_output.hpp>
#include <shared/runtime/executable_path.hpp>

#include "language_server.hpp"
#include "standard_input.hpp"

int main() {
    shade::standard_input::read_bytes_unchanged();
    shade::standard_output::write_bytes_unchanged();

    const auto program = shade::executable_path::get();
    shade::message_connection connection(std::cin, std::cout);
    shade::language_server server(connection, program.empty() ? program : program.parent_path() / "lib");

    return server.run();
}

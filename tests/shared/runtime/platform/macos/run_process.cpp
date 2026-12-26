//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "../../run_process.hpp"

#include <cstdlib>

#include <sys/wait.h>

int32_t run_in_terminal(const std::string &program, const std::vector<std::string> &arguments, const std::filesystem::path &folder, const std::filesystem::path &input, const std::filesystem::path &output, const std::filesystem::path &errors) {
    std::string command = "cd '" + folder.string() + "' && '" + program + "'";

    for (const auto &argument : arguments) {
        command += " '" + argument + "'";
    }

    if (!input.empty()) {
        command += " < '" + input.string() + "'";
    }

    const int status = std::system((command + " > '" + output.string() + "' 2> '" + errors.string() + "'").c_str());

    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

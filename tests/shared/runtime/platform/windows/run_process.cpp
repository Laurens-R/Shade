//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "../../run_process.hpp"

#include <cstdlib>

int32_t run_in_terminal(const std::string &program, const std::vector<std::string> &arguments, const std::filesystem::path &folder, const std::filesystem::path &input, const std::filesystem::path &output, const std::filesystem::path &errors) {
    std::string command = "cd /d \"" + folder.string() + "\" && \"" + program + "\"";

    for (const auto &argument : arguments) {
        command += " \"" + argument + "\"";
    }

    if (!input.empty()) {
        command += " < \"" + input.string() + "\"";
    }

    //`cmd` removes the first and the last quote of the complete line
    return std::system(("\"" + command + " > \"" + output.string() + "\" 2> \"" + errors.string() + "\"\"").c_str());
}

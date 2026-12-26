//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TESTS_RUN_PROCESS_HPP
#define SHADE_TESTS_RUN_PROCESS_HPP

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "../../source/source_folder.hpp"

/// What a process has done.
struct process_result {
    /// -1 if the process could not be started, or did not end normally.
    int32_t exit_code = -1;
    std::string output{};
    std::string errors{};

    bool operator==(const process_result &) const = default;
};

inline std::ostream &operator<<(std::ostream &stream, const process_result &result) {
    return stream << "exit code " << result.exit_code << "\noutput:\n" << result.output << "\nerrors:\n" << result.errors;
}

/// Starts a program in this folder and waits for its end. The program is a path or a name to look for, as in a terminal. The output and the errors are written to the two files. Returns the exit code. Each operating system has its own implementation in `platform`.
/// Without an input, the path is empty.
int32_t run_in_terminal(const std::string &program, const std::vector<std::string> &arguments, const std::filesystem::path &folder, const std::filesystem::path &input, const std::filesystem::path &output, const std::filesystem::path &errors);

/// The files with the output are next to those of the test, so the folder of the test must not use their names.
inline process_result run_process(const source_folder &files, const std::string &program, const std::vector<std::string> &arguments = {}, const std::filesystem::path &folder = std::filesystem::current_path(), const std::filesystem::path &input = {}) {
    const auto output = files.get("process_output.txt");
    const auto errors = files.get("process_errors.txt");
    const auto read = [](const std::filesystem::path &path, const std::ios::openmode mode) {
        std::ifstream file(path, mode);

        return std::string(std::istreambuf_iterator(file), {});
    };
    const auto exit_code = run_in_terminal(program, arguments, folder, input, output, errors);

    //the errors are written as text, which has other line endings on Windows. The bytes of the output never change.
    return {.exit_code = exit_code, .output = read(output, std::ios::binary), .errors = read(errors, std::ios::in)};
}

#endif //SHADE_TESTS_RUN_PROCESS_HPP

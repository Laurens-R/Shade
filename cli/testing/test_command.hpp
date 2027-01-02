//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_COMMAND_HPP
#define SHADE_TEST_COMMAND_HPP

#include <cstdint>
#include <filesystem>
#include <ostream>
#include <string>

#include "../command_arguments.hpp"
#include "test_report.hpp"

namespace shade {
    /// The work of `shade --test`. See /docs/runtime/testing.md#the-command.
    class test_command {
        private:
            const command_arguments &p_arguments;
            test_report p_report;
            std::ostream &p_errors;

            explicit test_command(const command_arguments &arguments, std::ostream &output, std::ostream &errors);

            /// The project folder is empty if the command was started with a file.
            void run_file(const std::string &path, const std::filesystem::path &project_folder);
            void run_files();
            [[nodiscard]] std::string describe_no_tests() const;

        public:
            /// Returns the exit code. The output must be the standard output to have the results in the right order with what the tests write.
            static int32_t run(const command_arguments &arguments, std::ostream &output, std::ostream &errors);
    };
} // shade

#endif //SHADE_TEST_COMMAND_HPP

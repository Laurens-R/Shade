//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_LANGUAGE_SERVER_HPP
#define SHADE_LANGUAGE_SERVER_HPP

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <vendor/nlohmann/json.hpp>

#include "features/diagnostic_reporter.hpp"
#include "message_connection.hpp"
#include "message_queue.hpp"
#include "open_documents.hpp"
#include "program_list.hpp"

namespace shade {
    /// How long the server waits after the last change before it shows the errors.
    inline constexpr std::chrono::milliseconds analysis_delay(200);

    /// Handles the messages of an editor until the editor stops. See /docs/integrations/lsp.md#main-loop.
    class language_server {
        private:
            message_connection &p_connection;
            message_queue p_queue;
            open_documents p_documents;
            program_list p_programs;
            diagnostic_reporter p_reporter;
            /// The folder that is open in the editor. Empty if there is none.
            std::filesystem::path p_workspace_folder;
            /// When the marked programs are analyzed. Empty if nothing has changed.
            std::optional<std::chrono::steady_clock::time_point> p_analysis_time;
            bool p_is_initialized = false;
            bool p_is_shut_down = false;
            bool p_has_exited = false;

            /// The work of the reader thread.
            void read_messages();

            void handle(const received_message &message);
            void handle_request(const std::string &method, const nlohmann::json &id, const nlohmann::json &params);
            void handle_notification(const std::string &method, const nlohmann::json &params);

            /// The result for a request about a place in a file.
            nlohmann::json answer(std::string_view method, const nlohmann::json &params);

            void initialize(const nlohmann::json &params);
            void set_settings(const nlohmann::json &settings);

            void mark(const std::optional<std::filesystem::path> &path);
            void delay_analysis();
            void report_diagnostics();

            void send_error(const nlohmann::json &id, int code, std::string_view text);
            void send_notification(std::string_view method, const nlohmann::json &params);
            /// Writes a mistake in the compiler or the server to the log of the editor.
            void log_error(const std::string &text);
            void log_failures();

        public:
            language_server(message_connection &connection, const std::filesystem::path &default_lib_folder);

            /// Returns the exit code of the process.
            int run();
    };
} // shade

#endif //SHADE_LANGUAGE_SERVER_HPP

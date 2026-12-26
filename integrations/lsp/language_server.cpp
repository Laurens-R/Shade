//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "language_server.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <format>
#include <thread>
#include <utility>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "document_uri.hpp"
#include "editor_cursor.hpp"
#include "features/completion_list.hpp"
#include "features/definition_lookup.hpp"
#include "features/document_outline.hpp"
#include "features/hover_text.hpp"
#include "features/signature_help.hpp"
#include "protocol_conversion.hpp"
#include "source_text.hpp"

namespace shade {
    namespace {
        constexpr std::string_view exit_method = "exit";
        constexpr std::string_view outline_method = "textDocument/documentSymbol";
        constexpr std::string_view definition_method = "textDocument/definition";
        constexpr std::string_view hover_method = "textDocument/hover";
        constexpr std::string_view completion_method = "textDocument/completion";
        constexpr std::string_view signature_method = "textDocument/signatureHelp";

        //the codes of the protocol
        constexpr int parse_error = -32700;
        constexpr int invalid_request = -32600;
        constexpr int method_not_found = -32601;
        constexpr int internal_error = -32603;
        constexpr int server_not_initialized = -32002;
        constexpr int error_message_type = 1;

        /// Null if the field does not exist, or if the value is not an object.
        const nlohmann::json &get_field(const nlohmann::json &value, const std::string_view name) {
            static const nlohmann::json missing;

            if (!value.is_object()) {
                return missing;
            }

            const auto field = value.find(name);

            return field == value.end() ? missing : *field;
        }

        /// Empty if it is something else.
        std::string get_text(const nlohmann::json &value) {
            return value.is_string() ? value.get<std::string>() : "";
        }

        std::string get_document_uri(const nlohmann::json &params) {
            return get_text(get_field(get_field(params, "textDocument"), "uri"));
        }

        std::filesystem::path get_workspace_folder(const nlohmann::json &params) {
            const auto &folders = get_field(params, "workspaceFolders");
            const auto &folder = folders.is_array() && !folders.empty() ? get_field(folders.front(), "uri") : get_field(params, "rootUri");

            return document_uri::get_path(get_text(folder)).value_or(std::filesystem::path());
        }

        /// The first answer that is not empty. The older analysis is only asked if the last one has none.
        auto find_answer(const std::vector<std::shared_ptr<program_analysis>> &analyses, const auto &get_answer, const auto &is_empty) {
            auto answer = decltype(get_answer(*analyses.front()))();

            for (const auto &analysis : analyses) {
                answer = get_answer(*analysis);

                if (!is_empty(answer)) {
                    break;
                }
            }

            return answer;
        }
    }

    language_server::language_server(message_connection &connection, const std::filesystem::path &default_lib_folder) : p_connection(connection), p_programs(p_documents, default_lib_folder) {
    }

    int language_server::run() {
        const std::jthread reader([this] { read_messages(); });

        while (!p_has_exited) {
            const auto result = p_queue.wait(p_analysis_time);

            if (result == message_queue::waiting_result::closed) {
                break;
            }

            //a mistake in one message must not end the server
            try {
                if (result == message_queue::waiting_result::message) {
                    handle(p_queue.take());
                } else {
                    report_diagnostics();
                }
            } catch (const std::exception &exception) {
                log_error(exception.what());
            }
        }

        return p_is_shut_down ? 0 : 1;
    }

    void language_server::read_messages() {
        while (auto message = p_connection.read()) {
            //nothing follows, and the editor does not have to close the stream
            const bool is_last = get_text(get_field(message->content, "method")) == exit_method;
            p_queue.push(std::move(*message));

            if (is_last) {
                break;
            }
        }

        p_queue.close();
    }

    void language_server::handle(const received_message &message) {
        if (!message.is_valid) {
            send_error(nullptr, parse_error, "The message is not valid JSON.");
            return;
        }

        if (!message.content.is_object()) {
            send_error(nullptr, invalid_request, "A message must be an object.");
            return;
        }

        const auto method = get_text(get_field(message.content, "method"));
        const auto &params = get_field(message.content, "params");

        //the server sends no requests, so an answer has no use
        if (method.empty()) {
            return;
        }

        if (!message.content.contains("id")) {
            handle_notification(method, params);
            return;
        }

        const auto &id = get_field(message.content, "id");

        try {
            handle_request(method, id, params);
        } catch (const std::exception &exception) {
            send_error(id, internal_error, exception.what());
        }
    }

    void language_server::handle_request(const std::string &method, const nlohmann::json &id, const nlohmann::json &params) {
        constexpr auto feature_methods = std::to_array({outline_method, definition_method, hover_method, completion_method, signature_method});
        nlohmann::json result;

        if (p_is_shut_down) {
            send_error(id, invalid_request, "The server has been shut down.");
            return;
        }

        if (method == "initialize") {
            initialize(params);
            result = protocol_conversion::get_capabilities();
        } else if (!p_is_initialized) {
            send_error(id, server_not_initialized, "The first request must be initialize.");
            return;
        } else if (method == "shutdown") {
            p_is_shut_down = true;
        } else if (std::ranges::contains(feature_methods, method)) {
            result = answer(method, params);
        } else {
            send_error(id, method_not_found, std::format("The server does not support {}.", method));
            return;
        }

        p_connection.write({{"id", id}, {"result", std::move(result)}});
        log_failures();
    }

    void language_server::handle_notification(const std::string &method, const nlohmann::json &params) {
        if (method == exit_method) {
            p_has_exited = true;
        } else if (!p_is_initialized) {
            //the protocol does not allow anything else before initialize
            return;
        } else if (method == "textDocument/didOpen" || method == "textDocument/didChange") {
            const auto &document = get_field(params, "textDocument");
            const auto &changes = get_field(params, "contentChanges");
            //each change is the complete text, so only the last one matters
            const auto &text = get_field(changes.is_array() && !changes.empty() ? changes.back() : document, "text");
            const auto &version = get_field(document, "version");

            if (text.is_string()) {
                mark(p_documents.set(get_document_uri(params), version.is_number_integer() ? std::optional(version.get<int64_t>()) : std::nullopt, cstring(get_text(text))));
            }
        } else if (method == "textDocument/didClose") {
            mark(p_documents.close(get_document_uri(params)));
        } else if (method == "workspace/didChangeWatchedFiles") {
            if (const auto &changes = get_field(params, "changes"); changes.is_array()) {
                for (const auto &change : changes) {
                    mark(p_documents.get_path(get_text(get_field(change, "uri"))));
                }
            }
        } else if (method == "workspace/didChangeConfiguration") {
            set_settings(get_field(params, "settings"));
        }
    }

    nlohmann::json language_server::answer(const std::string_view method, const nlohmann::json &params) {
        const auto path = p_documents.get_path(get_document_uri(params));
        const auto *const document = path ? p_documents.find(*path) : nullptr;
        const auto position = protocol_conversion::get_position(params);

        if (document == nullptr || (!position && method != outline_method)) {
            return nullptr;
        }

        const auto analyses = p_programs.find(*path);

        if (analyses.empty()) {
            return nullptr;
        }

        const auto is_empty = [](const auto &values) { return values.empty(); };
        const auto has_no_value = [](const auto &value) { return !value.has_value(); };

        if (method == outline_method) {
            return protocol_conversion::from_outline(find_answer(analyses, [&path](program_analysis &analysis) { return document_outline::get(analysis, *path); }, is_empty));
        }

        const source_text text(document->text);
        const editor_cursor cursor = {.path = *path, .text = text, .position = *position};

        if (method == definition_method) {
            auto locations = nlohmann::json::array();

            for (const auto &place : find_answer(analyses, [&cursor](program_analysis &analysis) { return definition_lookup::find_places(analysis, cursor); }, is_empty)) {
                locations.push_back(protocol_conversion::from_location(place, [this](const std::filesystem::path &file) { return p_documents.get_uri(file); }));
            }

            return locations;
        }

        if (method == hover_method) {
            const auto hover = find_answer(analyses, [&cursor](program_analysis &analysis) { return hover_text::get(analysis, cursor); }, has_no_value);

            return hover ? protocol_conversion::from_hover(hover->text, hover->range) : nullptr;
        }

        if (method == completion_method) {
            return protocol_conversion::from_completion(find_answer(analyses, [&cursor](program_analysis &analysis) { return completion_list::get(analysis, cursor); }, is_empty));
        }

        const auto signatures = find_answer(analyses, [&cursor](program_analysis &analysis) { return signature_help::get(analysis, cursor); }, has_no_value);

        return signatures ? protocol_conversion::from_signatures(*signatures) : nullptr;
    }

    void language_server::initialize(const nlohmann::json &params) {
        p_is_initialized = true;
        p_workspace_folder = get_workspace_folder(params);
        set_settings(get_field(params, "initializationOptions"));
    }

    void language_server::set_settings(const nlohmann::json &settings) {
        p_programs.set_settings(protocol_conversion::get_settings(settings, p_workspace_folder));
        delay_analysis();
    }

    void language_server::mark(const std::optional<std::filesystem::path> &path) {
        if (path) {
            p_programs.mark(*path);
            delay_analysis();
        }
    }

    void language_server::delay_analysis() {
        p_analysis_time = std::chrono::steady_clock::now() + analysis_delay;
    }

    void language_server::report_diagnostics() {
        p_analysis_time.reset();
        p_programs.analyze_all();

        const auto get_uri = [this](const std::filesystem::path &path) { return p_documents.get_uri(path); };

        for (const auto &diagnostics : p_reporter.update(p_programs.get_last_analyses())) {
            const auto *const document = p_documents.find(diagnostics.path);
            send_notification("textDocument/publishDiagnostics", protocol_conversion::from_diagnostics(diagnostics, get_uri, document != nullptr ? document->version : std::nullopt));
        }

        log_failures();
    }

    void language_server::send_error(const nlohmann::json &id, const int code, const std::string_view text) {
        p_connection.write({{"id", id}, {"error", {{"code", code}, {"message", text}}}});
    }

    void language_server::send_notification(const std::string_view method, const nlohmann::json &params) {
        p_connection.write({{"method", method}, {"params", params}});
    }

    void language_server::log_error(const std::string &text) {
        send_notification("window/logMessage", {{"type", error_message_type}, {"message", text}});
    }

    void language_server::log_failures() {
        for (const auto &failure : p_programs.take_failures()) {
            log_error(failure);
        }
    }
} // shade

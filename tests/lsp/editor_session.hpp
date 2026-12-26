//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TESTS_EDITOR_SESSION_HPP
#define SHADE_TESTS_EDITOR_SESSION_HPP

#include <condition_variable>
#include <functional>
#include <istream>
#include <mutex>
#include <ostream>
#include <queue>
#include <streambuf>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include <gtest/gtest.h>
#include <vendor/nlohmann/json.hpp>

#include <integrations/lsp/document_uri.hpp>
#include <integrations/lsp/language_server.hpp>
#include <integrations/lsp/message_connection.hpp>

#include "../source/source_folder.hpp"

/// A stream between two threads, such as the pipe between an editor and the server.
class pipe_buffer : public std::streambuf {
    private:
        std::mutex p_mutex;
        std::condition_variable p_change;
        std::string p_text;
        char p_character = 0;
        bool p_is_closed = false;

    protected:
        int_type underflow() override {
            std::unique_lock lock(p_mutex);
            p_change.wait(lock, [this] { return p_is_closed || !p_text.empty(); });

            if (p_text.empty()) {
                return traits_type::eof();
            }

            p_character = p_text.front();
            p_text.erase(0, 1);
            setg(&p_character, &p_character, &p_character + 1);

            return traits_type::to_int_type(p_character);
        }

        std::streamsize xsputn(const char *const text, const std::streamsize length) override {
            {
                const std::scoped_lock lock(p_mutex);
                p_text.append(text, static_cast<size_t>(length));
            }

            p_change.notify_all();

            return length;
        }

        int_type overflow(const int_type character) override {
            const char value = traits_type::to_char_type(character);
            xsputn(&value, 1);

            return character;
        }

    public:
        void close() {
            {
                const std::scoped_lock lock(p_mutex);
                p_is_closed = true;
            }

            p_change.notify_all();
        }
};

/// The side of the editor. A test sends messages with it, and compares the answers.
class editor_session {
    private:
        pipe_buffer p_to_server;
        pipe_buffer p_to_editor;
        std::istream p_server_input{&p_to_server};
        std::ostream p_server_output{&p_to_editor};
        std::istream p_editor_input{&p_to_editor};
        std::ostream p_editor_output{&p_to_server};
        shade::message_connection p_server{p_server_input, p_server_output};
        shade::message_connection p_editor{p_editor_input, p_editor_output};
        std::queue<nlohmann::json> p_notifications;
        int p_last_id = 0;

    public:
        source_folder folder;

        /// The server runs on the thread of the test, because the analysis needs its large stack. Returns the exit code.
        int run(const std::function<void(editor_session &)> &script) {
            const std::jthread editor([this, &script] {
                script(*this);
                p_to_server.close();
            });

            shade::language_server server(p_server, {});
            const int exit_code = server.run();
            p_to_editor.close();

            return exit_code;
        }

        void send(const std::string_view text) {
            p_editor_output << "Content-Length: " << text.length() << "\r\n\r\n" << text << std::flush;
        }

        void notify(const std::string_view method, const nlohmann::json &params = nlohmann::json::object()) {
            p_editor.write({{"method", method}, {"params", params}});
        }

        /// The next message of the server.
        nlohmann::json receive() {
            const auto message = p_editor.read();

            return message ? message->content : nlohmann::json("closed");
        }

        /// The complete answer. Notifications that come first are kept for `receive_notification`.
        nlohmann::json request(const std::string_view method, const nlohmann::json &params = nlohmann::json::object()) {
            p_editor.write({{"id", ++p_last_id}, {"method", method}, {"params", params}});

            while (true) {
                auto message = receive();

                if (!message.is_object() || message.contains("id")) {
                    return message;
                }

                p_notifications.push(std::move(message));
            }
        }

        nlohmann::json receive_notification() {
            if (p_notifications.empty()) {
                return receive();
            }

            auto message = std::move(p_notifications.front());
            p_notifications.pop();

            return message;
        }

        void initialize(const nlohmann::json &settings = nlohmann::json::object()) {
            request("initialize", {{"rootUri", get_uri("")}, {"initializationOptions", settings}});
            notify("initialized");
        }

        void stop() {
            request("shutdown");
            notify("exit");
        }

        [[nodiscard]] std::string get_uri(const std::string_view name) const {
            return shade::document_uri::get_uri(folder.get(name));
        }

        void open(const std::string_view name, const std::string_view text, const int version = 1) {
            notify("textDocument/didOpen", {{"textDocument", {{"uri", get_uri(name)}, {"languageId", "shade"}, {"version", version}, {"text", text}}}});
        }

        void change(const std::string_view name, const std::string_view text, const int version) {
            notify("textDocument/didChange", {{"textDocument", {{"uri", get_uri(name)}, {"version", version}}}, {"contentChanges", {{{"text", text}}}}});
        }

        void close(const std::string_view name) {
            notify("textDocument/didClose", {{"textDocument", {{"uri", get_uri(name)}}}});
        }

        /// The result of a request about a place in a file.
        nlohmann::json ask(const std::string_view method, const std::string_view name, const int line, const int character) {
            return request(method, {{"textDocument", {{"uri", get_uri(name)}}}, {"position", {{"line", line}, {"character", character}}}}).at("result");
        }
};

#endif //SHADE_TESTS_EDITOR_SESSION_HPP

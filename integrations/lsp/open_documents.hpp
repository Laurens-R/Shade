//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_OPEN_DOCUMENTS_HPP
#define SHADE_OPEN_DOCUMENTS_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <shared/utils/cstring.hpp>

namespace shade {
    struct open_document {
        /// As the editor has written it.
        std::string uri;
        /// The real path.
        std::filesystem::path path;
        std::optional<int64_t> version;
        cstring text;
    };

    /// The files that are open in the editor, with the texts that the user sees. See /docs/integrations/lsp.md#files-and-positions.
    class open_documents {
        private:
            /// In the order in which they were opened.
            std::vector<open_document> p_documents;

        public:
            /// Opens the file, or replaces its text. Returns its real path. A text that is not a file is ignored.
            std::optional<std::filesystem::path> set(const std::string &uri, std::optional<int64_t> version, const cstring &text);

            /// Returns the real path of the file, or nothing if it was not open.
            std::optional<std::filesystem::path> close(std::string_view uri);

            /// The real path. An open file keeps the one that it had when it was opened.
            [[nodiscard]] std::optional<std::filesystem::path> get_path(std::string_view uri) const;

            /// The URI that the editor uses if the file is open.
            [[nodiscard]] std::string get_uri(const std::filesystem::path &path) const;

            /// Returns nullptr if the file is not open.
            [[nodiscard]] const open_document *find(const std::filesystem::path &path) const;

            [[nodiscard]] const std::vector<open_document> &get_all() const;

            /// In the form that the compiler needs, see `compile_options`.
            [[nodiscard]] std::unordered_map<std::filesystem::path::string_type, cstring> get_texts() const;
    };
} // shade

#endif //SHADE_OPEN_DOCUMENTS_HPP

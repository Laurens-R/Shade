//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "open_documents.hpp"

#include <algorithm>
#include <ranges>

#include <compiler/frontend/source/source_finder.hpp>

#include "document_uri.hpp"

namespace shade {
    std::optional<std::filesystem::path> open_documents::set(const std::string &uri, const std::optional<int64_t> version, const cstring &text) {
        const auto path = get_path(uri);

        if (!path) {
            return std::nullopt;
        }

        if (const auto document = std::ranges::find(p_documents, uri, &open_document::uri); document != p_documents.end()) {
            document->version = version;
            document->text = text;
        } else {
            p_documents.push_back({.uri = uri, .path = *path, .version = version, .text = text});
        }

        return path;
    }

    std::optional<std::filesystem::path> open_documents::close(const std::string_view uri) {
        const auto document = std::ranges::find(p_documents, uri, &open_document::uri);

        if (document == p_documents.end()) {
            return std::nullopt;
        }

        auto path = std::move(document->path);
        p_documents.erase(document);

        return path;
    }

    std::optional<std::filesystem::path> open_documents::get_path(const std::string_view uri) const {
        if (const auto document = std::ranges::find(p_documents, uri, &open_document::uri); document != p_documents.end()) {
            return document->path;
        }

        const auto path = document_uri::get_path(uri);

        return path ? std::optional(source_finder::get_real_path(*path)) : std::nullopt;
    }

    std::string open_documents::get_uri(const std::filesystem::path &path) const {
        const auto *const document = find(path);

        return document != nullptr ? document->uri : document_uri::get_uri(path);
    }

    const open_document *open_documents::find(const std::filesystem::path &path) const {
        //a file can be open twice, through a symbolic link
        const auto documents = p_documents | std::views::reverse;
        const auto document = std::ranges::find(documents, path, &open_document::path);

        return document != documents.end() ? &*document : nullptr;
    }

    const std::vector<open_document> &open_documents::get_all() const {
        return p_documents;
    }

    std::unordered_map<std::filesystem::path::string_type, cstring> open_documents::get_texts() const {
        std::unordered_map<std::filesystem::path::string_type, cstring> texts;

        for (const auto &document : p_documents) {
            texts.insert_or_assign(document.path.native(), document.text);
        }

        return texts;
    }
} // shade

#include "aurora/catalog/CollectionsAndTags.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::catalog {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

std::string toLowerAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

} // namespace

Result<std::string> normalizeTag(std::string_view rawTag) {
    std::size_t start = 0;
    while (start < rawTag.size() && std::isspace(static_cast<unsigned char>(rawTag[start]))) {
        ++start;
    }
    std::size_t end = rawTag.size();
    while (end > start && std::isspace(static_cast<unsigned char>(rawTag[end - 1]))) {
        --end;
    }
    const auto trimmed = rawTag.substr(start, end - start);
    if (trimmed.empty() || trimmed.size() > 64U) {
        return Result<std::string>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                  "error.catalog.invalid_tag",
                                                  "Tag must be 1..64 characters", false));
    }
    for (char ch : trimmed) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20U || uch == 0x7fU) {
            return Result<std::string>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                      "error.catalog.invalid_tag",
                                                      "Tag contains control characters", false));
        }
    }
    return Result<std::string>::ok(std::string(trimmed));
}

void CollectionsAndTagsRepo::setFavorite(std::string_view mediaId, bool favorite) {
    if (favorite) {
        favorites_.insert(std::string(mediaId));
    } else {
        favorites_.erase(std::string(mediaId));
    }
}

bool CollectionsAndTagsRepo::isFavorite(std::string_view mediaId) const {
    return favorites_.contains(std::string(mediaId));
}

std::vector<std::string> CollectionsAndTagsRepo::listFavorites() const {
    std::vector<std::string> out(favorites_.begin(), favorites_.end());
    std::sort(out.begin(), out.end());
    return out;
}

Result<void> CollectionsAndTagsRepo::addTag(std::string_view mediaId, std::string_view rawTag) {
    auto norm = normalizeTag(rawTag);
    if (norm.isErr()) {
        return Result<void>::err(norm.error());
    }
    const std::string key = toLowerAscii(norm.value());
    itemTags_[std::string(mediaId)].try_emplace(key, std::move(norm).value());
    return Result<void>::ok();
}

Result<void> CollectionsAndTagsRepo::bulkAddTag(const std::vector<std::string>& mediaIds,
                                                std::string_view rawTag) {
    auto norm = normalizeTag(rawTag);
    if (norm.isErr()) {
        return Result<void>::err(norm.error());
    }
    for (const auto& id : mediaIds) {
        if (auto res = addTag(id, norm.value()); res.isErr()) {
            return res;
        }
    }
    return Result<void>::ok();
}

void CollectionsAndTagsRepo::removeTag(std::string_view mediaId, std::string_view rawTag) {
    const auto it = itemTags_.find(std::string(mediaId));
    if (it == itemTags_.end()) {
        return;
    }
    it->second.erase(toLowerAscii(rawTag));
}

std::vector<std::string> CollectionsAndTagsRepo::tagsForItem(std::string_view mediaId) const {
    std::vector<std::string> out;
    const auto it = itemTags_.find(std::string(mediaId));
    if (it != itemTags_.end()) {
        for (const auto& [k, display] : it->second) {
            (void)k;
            out.push_back(display);
        }
        std::sort(out.begin(), out.end());
    }
    return out;
}

std::vector<std::string> CollectionsAndTagsRepo::findByTag(std::string_view rawTag) const {
    const auto norm = normalizeTag(rawTag);
    if (norm.isErr()) {
        return {};
    }
    const std::string needle = toLowerAscii(norm.value());
    std::vector<std::string> out;
    for (const auto& [id, tags] : itemTags_) {
        if (tags.contains(needle)) {
            out.push_back(id);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

Result<void> CollectionsAndTagsRepo::addToCollection(std::string_view collectionName,
                                                     std::string_view mediaId) {
    auto norm = normalizeTag(collectionName);
    if (norm.isErr()) {
        return Result<void>::err(norm.error());
    }
    collections_[norm.value()].insert(std::string(mediaId));
    return Result<void>::ok();
}

std::vector<std::string>
CollectionsAndTagsRepo::itemsInCollection(std::string_view collectionName) const {
    const auto it = collections_.find(std::string(collectionName));
    if (it == collections_.end()) {
        return {};
    }
    std::vector<std::string> out(it->second.begin(), it->second.end());
    std::sort(out.begin(), out.end());
    return out;
}

void CollectionsAndTagsRepo::clearAllLibraryData() {
    favorites_.clear();
    itemTags_.clear();
    collections_.clear();
}

} // namespace aurora::catalog

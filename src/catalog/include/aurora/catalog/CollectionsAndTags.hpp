#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace aurora::catalog {

[[nodiscard]] domain::errors::Result<std::string> normalizeTag(std::string_view rawTag);

class CollectionsAndTagsRepo final {
  public:
    void setFavorite(std::string_view mediaId, bool favorite);
    [[nodiscard]] bool isFavorite(std::string_view mediaId) const;
    [[nodiscard]] std::vector<std::string> listFavorites() const;

    [[nodiscard]] domain::errors::Result<void> addTag(std::string_view mediaId,
                                                      std::string_view rawTag);
    [[nodiscard]] domain::errors::Result<void> bulkAddTag(const std::vector<std::string>& mediaIds,
                                                          std::string_view rawTag);
    void removeTag(std::string_view mediaId, std::string_view rawTag);
    [[nodiscard]] std::vector<std::string> tagsForItem(std::string_view mediaId) const;
    [[nodiscard]] std::vector<std::string> findByTag(std::string_view rawTag) const;

    [[nodiscard]] domain::errors::Result<void> addToCollection(std::string_view collectionName,
                                                               std::string_view mediaId);
    [[nodiscard]] std::vector<std::string> itemsInCollection(std::string_view collectionName) const;

    void clearAllLibraryData();

  private:
    std::unordered_set<std::string> favorites_;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> itemTags_;
    std::unordered_map<std::string, std::unordered_set<std::string>> collections_;
};

} // namespace aurora::catalog

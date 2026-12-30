#include "aurora/catalog/CollectionsAndTags.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

namespace {

using namespace aurora::catalog;

} // namespace

TEST_CASE("Slice 171: Favorites, normalized tags, collections, and bulk ops", "[tags]") {
    CollectionsAndTagsRepo repo;

    // Favorites
    repo.setFavorite("m1", true);
    repo.setFavorite("m2", true);
    repo.setFavorite("m1", false);
    REQUIRE(repo.listFavorites() == std::vector<std::string>{"m2"});

    // Tag normalization & case-insensitive uniqueness
    REQUIRE(repo.addTag("m1", "  Sci-Fi  ").isOk());
    REQUIRE(repo.addTag("m1", "sci-fi").isOk());
    REQUIRE(repo.tagsForItem("m1").size() == 1);
    REQUIRE(repo.findByTag("SCI-FI") == std::vector<std::string>{"m1"});

    // Hostile tags rejected
    REQUIRE(repo.addTag("m1", "").isErr());
    REQUIRE(repo.addTag("m1", std::string(100, 'X')).isErr());
    REQUIRE(repo.addTag("m1", std::string_view("bad\0tag", 7)).isErr());

    // Bulk tagging & collections
    REQUIRE(repo.bulkAddTag({"m1", "m2", "m3"}, "4K").isOk());
    REQUIRE(repo.findByTag("4k").size() == 3);
    REQUIRE(repo.addToCollection("Documentaries", "m2").isOk());
    REQUIRE(repo.itemsInCollection("Documentaries") == std::vector<std::string>{"m2"});

    // Clear all removes everything
    repo.clearAllLibraryData();
    REQUIRE(repo.listFavorites().empty());
    REQUIRE(repo.findByTag("4k").empty());
    REQUIRE(repo.itemsInCollection("Documentaries").empty());
}

#include "aurora/domain/perf/MemoryBudgets.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

namespace {

using namespace aurora::domain::perf;

} // namespace

TEST_CASE("Slice 139: Cache budgets, LRU eviction, trim signals, and 8h simulated session",
          "[memory_budget]") {
    SECTION("platform defaults differentiate desktop vs low-RAM mobile") {
        const auto desktop = PlatformMemoryBudgets::defaults(MemoryProfile::Desktop);
        const auto mobile = PlatformMemoryBudgets::defaults(MemoryProfile::LowRamMobile);
        REQUIRE(desktop.thumbnailCacheBytes > mobile.thumbnailCacheBytes);
        REQUIRE(desktop.engineDemuxCacheBytes > mobile.engineDemuxCacheBytes);
    }

    SECTION("8-hour simulated session keeps bounded memory with LRU eviction and trim response") {
        constexpr std::uint64_t kThumbBudget = 4096;
        BoundedLruByteCache<std::string, int> thumbCache(kThumbBudget);
        MemoryBudgetManager manager;
        manager.registerCache("thumbnails", kThumbBudget, [&](std::uint64_t target) {
            thumbCache.setMaxBytes(target);
            manager.updateUsage("thumbnails", thumbCache.currentBytes());
        });

        // 20,000 simulated opens/thumbnails/seeks (~8h session)
        for (int i = 0; i < 20'000; ++i) {
            thumbCache.put("thumb_" + std::to_string(i), i, 256);
            REQUIRE(thumbCache.currentBytes() <= kThumbBudget);
        }
        manager.updateUsage("thumbnails", thumbCache.currentBytes(), thumbCache.evictionCount());
        REQUIRE(thumbCache.evictionCount() > 0);
        REQUIRE(thumbCache.currentBytes() <= kThumbBudget);

        manager.onTrimMemory(TrimLevel::Moderate);
        REQUIRE(thumbCache.currentBytes() <= kThumbBudget / 2);

        manager.onTrimMemory(TrimLevel::Critical);
        REQUIRE(thumbCache.currentBytes() == 0);

        const auto stats = manager.snapshots();
        REQUIRE(stats.size() == 1);
        REQUIRE(stats[0].trimEvents == 2);
    }
}

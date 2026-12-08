#include "aurora/ui/bridge/WindowGeometry.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <variant>

namespace aurora::ui::bridge {

namespace {

constexpr std::string_view kKeyX = "ui.window.x";
constexpr std::string_view kKeyY = "ui.window.y";
constexpr std::string_view kKeyWidth = "ui.window.width";
constexpr std::string_view kKeyHeight = "ui.window.height";
constexpr std::string_view kKeyMaximized = "ui.window.maximized";
constexpr int kMinVisibleOverlapPx = 64;

[[nodiscard]] int readIntSetting(aurora::app::ISettingsStore& store, std::string_view key,
                                 int fallback) {
    if (auto res = store.get(key); res.isOk() && res.value().has_value()) {
        if (const auto* val = std::get_if<std::int64_t>(&*res.value())) {
            return static_cast<int>(*val);
        }
    }
    return fallback;
}

[[nodiscard]] bool readBoolSetting(aurora::app::ISettingsStore& store, std::string_view key,
                                   bool fallback) {
    if (auto res = store.get(key); res.isOk() && res.value().has_value()) {
        if (const auto* val = std::get_if<bool>(&*res.value())) {
            return *val;
        }
    }
    return fallback;
}

[[nodiscard]] bool isVisibleOnScreen(const QRect& windowRect, const QRect& screenRect) {
    if (!screenRect.isValid()) {
        return false;
    }
    const QRect intersection = windowRect.intersected(screenRect);
    if (intersection.width() < std::min(kMinVisibleOverlapPx, windowRect.width()) ||
        intersection.height() < std::min(kMinVisibleOverlapPx, windowRect.height())) {
        return false;
    }
    // Ensure title bar top edge remains reachable within the screen's vertical bounds.
    return windowRect.top() >= screenRect.top() - 16 &&
           windowRect.top() <= screenRect.bottom() - 40;
}

} // namespace

WindowGeometryState WindowGeometryManager::validate(const WindowGeometryState& saved,
                                                    const QList<QRect>& availableScreens,
                                                    const QRect& primaryScreen, int minWidth,
                                                    int minHeight) {
    WindowGeometryState out = saved;
    out.width = std::max(out.width, minWidth);
    out.height = std::max(out.height, minHeight);

    const QRect fallbackScreen =
        primaryScreen.isValid()
            ? primaryScreen
            : (!availableScreens.isEmpty() ? availableScreens.first() : QRect(0, 0, 1280, 720));

    const QRect candidate(out.x, out.y, out.width, out.height);
    for (const QRect& screen : availableScreens) {
        if (isVisibleOnScreen(candidate, screen)) {
            out.width = std::min(out.width, std::max(minWidth, screen.width()));
            out.height = std::min(out.height, std::max(minHeight, screen.height()));
            return out;
        }
    }

    // Saved geometry is off-screen (e.g., monitor disconnected); clamp and center on primary.
    out.width = std::min(out.width, std::max(minWidth, fallbackScreen.width()));
    out.height = std::min(out.height, std::max(minHeight, fallbackScreen.height()));
    out.x = fallbackScreen.x() + std::max(0, (fallbackScreen.width() - out.width) / 2);
    out.y = fallbackScreen.y() + std::max(0, (fallbackScreen.height() - out.height) / 2);
    return out;
}

WindowGeometryState WindowGeometryManager::load(aurora::app::ISettingsStore& store,
                                                const QList<QRect>& availableScreens,
                                                const QRect& primaryScreen, int minWidth,
                                                int minHeight) {
    WindowGeometryState saved;
    saved.x = readIntSetting(store, kKeyX, saved.x);
    saved.y = readIntSetting(store, kKeyY, saved.y);
    saved.width = readIntSetting(store, kKeyWidth, saved.width);
    saved.height = readIntSetting(store, kKeyHeight, saved.height);
    saved.maximized = readBoolSetting(store, kKeyMaximized, saved.maximized);
    return validate(saved, availableScreens, primaryScreen, minWidth, minHeight);
}

void WindowGeometryManager::save(aurora::app::ISettingsStore& store,
                                 const WindowGeometryState& state) {
    (void)store.set(kKeyX, static_cast<std::int64_t>(state.x));
    (void)store.set(kKeyY, static_cast<std::int64_t>(state.y));
    (void)store.set(kKeyWidth, static_cast<std::int64_t>(state.width));
    (void)store.set(kKeyHeight, static_cast<std::int64_t>(state.height));
    (void)store.set(kKeyMaximized, state.maximized);
}

} // namespace aurora::ui::bridge

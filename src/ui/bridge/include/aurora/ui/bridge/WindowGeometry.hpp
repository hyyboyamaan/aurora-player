#pragma once

#include "aurora/app/ISettingsStore.hpp"

#include <QList>
#include <QRect>

namespace aurora::ui::bridge {

/// Persisted logical window geometry and maximized state.
struct WindowGeometryState {
    int x{100};
    int y{100};
    int width{1024};
    int height{640};
    bool maximized{false};
};

/// Validates and persists window geometry across connected screens and DPI changes.
class WindowGeometryManager {
  public:
    static constexpr int kDefaultMinWidth = 360;
    static constexpr int kDefaultMinHeight = 360;

    [[nodiscard]] static WindowGeometryState validate(const WindowGeometryState& saved,
                                                      const QList<QRect>& availableScreens,
                                                      const QRect& primaryScreen,
                                                      int minWidth = kDefaultMinWidth,
                                                      int minHeight = kDefaultMinHeight);

    [[nodiscard]] static WindowGeometryState load(aurora::app::ISettingsStore& store,
                                                  const QList<QRect>& availableScreens,
                                                  const QRect& primaryScreen,
                                                  int minWidth = kDefaultMinWidth,
                                                  int minHeight = kDefaultMinHeight);

    static void save(aurora::app::ISettingsStore& store, const WindowGeometryState& state);
};

} // namespace aurora::ui::bridge

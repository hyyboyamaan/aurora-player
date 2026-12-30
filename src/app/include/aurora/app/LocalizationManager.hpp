#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::app {

enum class LayoutDirection {
    LeftToRight,
    RightToLeft,
};

struct LocaleDescriptor final {
    std::string code;
    std::string displayName;
    LayoutDirection direction{LayoutDirection::LeftToRight};
};

class LocalizationManager final {
  public:
    LocalizationManager();

    [[nodiscard]] std::vector<LocaleDescriptor> availableLocales() const;
    [[nodiscard]] std::string selectedLocale() const noexcept {
        return selectedLocale_;
    }
    [[nodiscard]] std::string effectiveLocale() const;
    [[nodiscard]] LayoutDirection effectiveDirection() const;

    bool setSelectedLocale(std::string_view localeCode);
    void setSystemLocaleForTesting(std::string_view localeCode);

    [[nodiscard]] std::string translateErrorKey(std::string_view errorKey) const;
    [[nodiscard]] std::string translateUi(std::string_view key, int pluralCount = -1) const;

    [[nodiscard]] std::string formatDuration(std::int64_t milliseconds) const;
    [[nodiscard]] std::string formatFileSize(std::uint64_t bytes) const;
    [[nodiscard]] std::string formatNumber(std::int64_t value) const;
    [[nodiscard]] std::string formatDate(int year, int month, int day) const;

  private:
    std::string selectedLocale_{"system"};
    std::string systemLocale_{"en"};
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> catalogs_;
};

} // namespace aurora::app

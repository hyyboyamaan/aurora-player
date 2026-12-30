#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app {

inline constexpr std::size_t kMaxThemeJsonBytes = 16384;
inline constexpr std::uint32_t kSupportedThemeVersion = 1;

enum class ThemeDensity {
    Compact,
    Comfortable,
    Spacious,
};

struct UserThemeSpec final {
    std::uint32_t version{kSupportedThemeVersion};
    std::string name;
    std::string accentHex{"#3B82F6"};
    std::string surfaceHex{"#111827"};
    std::string surfaceVariantHex{"#1F2937"};
    std::string onSurfaceHex{"#F9FAFB"};
    ThemeDensity density{ThemeDensity::Comfortable};
    double radiusScale{1.0};
    double motionScale{1.0};
};

[[nodiscard]] double densityMultiplier(ThemeDensity density) noexcept;
[[nodiscard]] double computeContrastRatio(std::string_view hexFg, std::string_view hexBg);
[[nodiscard]] domain::errors::Result<UserThemeSpec>
parseAndValidateUserTheme(std::string_view jsonText, bool highContrastLocked = false);

class UserThemeStore final {
  public:
    [[nodiscard]] domain::errors::Result<void> addTheme(const UserThemeSpec& theme);
    bool removeTheme(std::string_view name);
    [[nodiscard]] const std::vector<UserThemeSpec>& themes() const noexcept {
        return themes_;
    }

  private:
    std::vector<UserThemeSpec> themes_;
};

} // namespace aurora::app

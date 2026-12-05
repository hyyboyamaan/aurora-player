#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace aurora::app {

using SettingValue = std::variant<bool, std::int64_t, double, std::string>;

class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;

    [[nodiscard]] virtual domain::errors::Result<std::optional<SettingValue>> get(
        std::string_view key
    ) const = 0;
    virtual domain::errors::Result<void> set(std::string_view key, const SettingValue& value) = 0;
    virtual domain::errors::Result<void> remove(std::string_view key) = 0;
    [[nodiscard]] virtual bool contains(std::string_view key) const = 0;
};

} // namespace aurora::app

#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app {

enum class CliAction {
    Run,
    ShowHelp,
    ShowVersion,
};

enum class CliTargetKind {
    LocalFile,
    LocalDirectory,
    NetworkUrl,
};

struct CliTarget {
    std::string original;
    std::string resolved;
    CliTargetKind kind{CliTargetKind::LocalFile};
    bool requiresNetworkConfirmation{false};
};

struct CliOptions {
    bool enqueue{false};
    bool fullscreen{false};
    bool paused{false};
    bool newInstance{false};
    bool e2eSmoke{false};
    bool openGallery{false};
    std::optional<double> startSeconds;
    std::vector<CliTarget> targets;
};

struct CliParseResult {
    bool ok{true};
    CliAction action{CliAction::Run};
    CliOptions options;
    std::string error;
    std::string output;
};

class CliParser {
  public:
    static constexpr std::size_t kMaxArgLength = 4096;
    static constexpr std::size_t kMaxTargetCount = 1024;

    static CliParseResult parse(const std::vector<std::string>& args,
                                const std::filesystem::path& cwd = std::filesystem::current_path());

    static std::optional<double> parseStartTimeSeconds(std::string_view value);
    static std::string helpText();
    static std::string versionText();
};

} // namespace aurora::app

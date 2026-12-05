#include "aurora/ui/bridge/AppViewModel.hpp"

#include "aurora/domain/BuildInfo.hpp"

namespace aurora::ui::bridge {

AppViewModel::AppViewModel(QObject* parent) : QObject(parent) {}

QString AppViewModel::appVersion() const {
    const auto v = aurora::domain::BuildInfo::version();
    return QString::fromUtf8(v.data(), static_cast<qsizetype>(v.size()));
}

void AppViewModel::navigateTo(const QString& route) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "AppViewModel::navigateTo");
    if (route != QStringLiteral("player") && route != QStringLiteral("library") &&
        route != QStringLiteral("settings")) {
        return;
    }
    if (currentRoute_ != route) {
        currentRoute_ = route;
        emit currentRouteChanged();
    }
}

} // namespace aurora::ui::bridge

#pragma once

#include "aurora/app/concurrency/ThreadAffinity.hpp"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace aurora::ui::bridge {

/// Narrow QObject view model for global navigation and application-level UI state.
class AppViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString currentRoute READ currentRoute NOTIFY currentRouteChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

  public:
    explicit AppViewModel(QObject* parent = nullptr);

    [[nodiscard]] QString currentRoute() const noexcept {
        return currentRoute_;
    }
    [[nodiscard]] QString appVersion() const;

    Q_INVOKABLE void navigateTo(const QString& route);

  signals:
    void currentRouteChanged();

  private:
    aurora::app::concurrency::ThreadAffinityChecker uiAffinity_{};
    QString currentRoute_{QStringLiteral("player")};
};

} // namespace aurora::ui::bridge

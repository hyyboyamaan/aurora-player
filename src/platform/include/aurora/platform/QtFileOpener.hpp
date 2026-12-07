#pragma once

#include "aurora/app/IFileOpener.hpp"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <string>

namespace aurora::platform {

/// Desktop Qt platform adapter for IFileOpener.
/// Requests native QtQuick.Dialogs FileDialog / FolderDialog presentation via signals
/// without depending on QtWidgets, and derives all filters from MediaFileFilters.
class QtFileOpener final : public QObject, public aurora::app::IFileOpener {
    Q_OBJECT

  public:
    explicit QtFileOpener(QObject* parent = nullptr);
    ~QtFileOpener() override;

    void setInitialDirectory(std::string directory) override;
    [[nodiscard]] std::string lastDirectory() const override;

    void openFiles(aurora::app::FileOpenMode mode, OpenCallback onDone) override;

    [[nodiscard]] Q_INVOKABLE QStringList mediaNameFilters() const;
    [[nodiscard]] Q_INVOKABLE QStringList subtitleNameFilters() const;

  public slots:
    void completeSelection(const QList<QUrl>& urls);
    void cancelSelection();

  signals:
    void dialogRequested(int mode, const QStringList& nameFilters, const QUrl& initialFolder);

  private:
    OpenCallback pendingCallback_{};
    std::string initialDirectory_{};
    std::string lastDirectory_{};
};

} // namespace aurora::platform

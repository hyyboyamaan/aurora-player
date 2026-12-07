#include <QQmlEngine>
#include <QtQuickTest>

class QmlComponentsSetup final : public QObject {
    Q_OBJECT

  public:
    QmlComponentsSetup() = default;

  public slots:
    void qmlEngineAvailable(QQmlEngine* /*engine*/) {}
};

QUICK_TEST_MAIN_WITH_SETUP(qml_components, QmlComponentsSetup)
#include "test_qml_components.moc"

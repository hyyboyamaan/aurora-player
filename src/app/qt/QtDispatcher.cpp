#include "QtDispatcher.hpp"

#ifdef AURORA_HAS_QT
#include <QMetaObject>
#include <QTimer>
#include <utility>

namespace aurora::app::qt {

QtDispatcher::QtDispatcher(QObject* target)
    : target_(target), targetThread_(target != nullptr ? target->thread() : nullptr) {}

void QtDispatcher::post(aurora::app::concurrency::Task task) {
    if (!task || target_.isNull()) {
        return;
    }
    QMetaObject::invokeMethod(
        target_.data(), [fn = std::move(task)]() mutable { fn(); }, Qt::QueuedConnection);
}

void QtDispatcher::postDelayed(std::chrono::milliseconds delay,
                               aurora::app::concurrency::Task task) {
    if (!task || target_.isNull()) {
        return;
    }
    const int ms = delay.count() > 0 ? static_cast<int>(delay.count()) : 0;
    QMetaObject::invokeMethod(
        target_.data(),
        [target = target_, ms, fn = std::move(task)]() mutable {
            if (target.isNull()) {
                return;
            }
            QTimer::singleShot(ms, target.data(), [fn = std::move(fn)]() mutable { fn(); });
        },
        Qt::QueuedConnection);
}

bool QtDispatcher::isCurrentThread() const noexcept {
    return targetThread_ != nullptr && QThread::currentThread() == targetThread_;
}

} // namespace aurora::app::qt
#endif

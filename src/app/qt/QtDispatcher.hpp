#pragma once

#include "aurora/app/concurrency/IDispatcher.hpp"

#ifdef AURORA_HAS_QT
#include <QObject>
#include <QPointer>
#include <QThread>

namespace aurora::app::qt {

class QtDispatcher final : public aurora::app::concurrency::IDispatcher {
  public:
    explicit QtDispatcher(QObject* target);

    void post(aurora::app::concurrency::Task task) override;
    void postDelayed(std::chrono::milliseconds delay, aurora::app::concurrency::Task task) override;
    [[nodiscard]] bool isCurrentThread() const noexcept override;

  private:
    QPointer<QObject> target_;
    QThread* targetThread_{nullptr};
};

} // namespace aurora::app::qt
#endif

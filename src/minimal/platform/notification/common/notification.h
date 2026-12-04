#pragma once

// VSCode `INotificationService`（platform/notification/common/notification.ts）的最小对位。
//
// Severity 对位基准 notification.ts:15 `export import Severity = BaseSeverity`：
// 直接复用 base/common/severity.h 的 foundation::Severity（含 Ignore 的完整四值），
// 不再自造第二套三值枚举（此前丢 Ignore 属自造简化物）。status 是独立方法而非等级。
// 实现通过 didNotify 信号推送（对位官方 onDidAddNotification 事件），UI 层订阅渲染。
// 载荷是纯数据（无 QWidget），platform 层 headless 可测。不负责显示时长/进度条/按钮的 UI
// 呈现，也不在 platform 层保留通知历史——那属 workbench 层职责（官方 NotificationsModel）。
// 默认实现 NotificationService 在 workbench/services/notification/common/notificationService.h（基准分两文件）。

#include "platform/instantiation/common/instantiation.h"
#include "base/common/lifecycle.h" // IDisposable（status 句柄）
#include "base/common/severity.h"

#include <QDateTime>
#include <QString>
#include <QObject>

#include <functional>
#include <memory>
#include <utility>

namespace nextpilot::plotscope::notification {

// 对位基准 notification.ts:15 export import Severity = BaseSeverity。
using nextpilot::plotscope::foundation::Severity;

// 对位基准 notification.ts:140 INotification。
struct INotification
{
    QString id; // 对位 INotification.id（去重标识，可选）
    Severity severity = Severity::Info;
    QString message;
    QString source;         // 产生方标识（可选）
    qint64 timestampMs = 0; // C++ 承载附加：毫秒 epoch（0 = 未填）
};

// 对位基准 notification.ts:245 INotificationHandle。C++ 承载：Event → 回调 + IDisposable 句柄，
// INotificationProgress → NoOpProgress（本仓无通知中心 UI，照抄基准 NoOpNotification 语义）。
struct INotificationProgress
{
    virtual ~INotificationProgress() = default;
    virtual void infinite() {}
    virtual void done() {}
    virtual void total(int) {}
    virtual void worked(int) {}
};

class INotificationHandle
{
public:
    virtual ~INotificationHandle() = default;
    virtual INotificationProgress &progress() = 0;
    virtual void updateSeverity(Severity) {}
    virtual void updateMessage(const QString &) {}
    virtual void close() {}
};

// 对位基准 notification.ts:475 NoOpNotification / NoOpProgress。
class NoOpProgress final : public INotificationProgress
{
public:
    void infinite() override {}
    void done() override {}
    void total(int) override {}
    void worked(int) override {}
};

class NoOpNotification final : public INotificationHandle
{
public:
    INotificationProgress &progress() override { return m_progress; }
    void updateSeverity(Severity) override {}
    void updateMessage(const QString &) override {}
    void close() override {}

private:
    NoOpProgress m_progress;
};

// 对位基准 notification.ts:388 INotificationService。
class INotificationService
{
public:
    virtual ~INotificationService() = default;

    // 对位基准 notify(notification): INotificationHandle。
    virtual std::unique_ptr<INotificationHandle> notify(const INotification &notification) = 0;

    // 便捷方法（对位基准 info/warn/error(message)：void）；source 为本仓承载附加。
    void info(const QString &message, const QString &source = QString())
    {
        INotification n;
        n.severity = Severity::Info;
        n.message = message;
        n.source = source;
        notify(n);
    }
    void warn(const QString &message, const QString &source = QString())
    {
        INotification n;
        n.severity = Severity::Warning;
        n.message = message;
        n.source = source;
        notify(n);
    }
    void error(const QString &message, const QString &source = QString())
    {
        INotification n;
        n.severity = Severity::Error;
        n.message = message;
        n.source = source;
        notify(n);
    }

    // 对位基准 prompt(severity, message, choices): INotificationHandle。
    // C++ 承载：choices 为 (label → callback) 列表（IPromptChoice 简化）。
    using PromptChoice = std::pair<QString, std::function<void()>>;
    virtual std::unique_ptr<INotificationHandle> prompt(Severity severity, const QString &message,
                                                        const QList<PromptChoice> &choices)
    {
        (void)severity;
        (void)message;
        (void)choices;
        return std::make_unique<NoOpNotification>();
    }

    // 对位基准 status(message, options): IStatusHandle。C++ 承载：IDisposable 句柄（撤销状态消息）。
    virtual std::unique_ptr<base::IDisposable> status(const QString &message,
                                                      const QString &source = QStringLiteral("status"))
    {
        info(message, source);
        return base::toDisposable([] {});
    }
};

} // namespace nextpilot::plotscope::notification

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<notification::INotificationService>
{
    static QString value() { return QStringLiteral("notificationService"); }
};
} // namespace nextpilot::plotscope::instantiation

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<
    ::nextpilot::plotscope::notification::INotificationService>
    NotificationService{"notificationService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench

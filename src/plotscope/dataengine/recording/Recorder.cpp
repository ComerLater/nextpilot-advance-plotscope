#include "Recorder.h"

#include "base/common/result.h"

namespace nextpilot::plotscope::rec {

using nextpilot::plotscope::contrib::fail;

Recorder::~Recorder() { close(nullptr); }

nextpilot::plotscope::contrib::Result<std::shared_ptr<Recorder>>
Recorder::create(const QString &formatId, const QString &backendId, const QString &endpoint,
                 const QByteArray &headerJson, QString *err)
{
    // 格式查表取工厂：身份 + 执行体一次登记，未注册或无工厂都报 eformat。
    const RecordingFormat *format = RecordingFormatRegistry::format(formatId);
    if (!format || !format->create)
    {
        if (err)
            *err = QStringLiteral("未注册的录制格式: %1").arg(formatId);
        return fail(QStringLiteral("eformat"), err ? *err : QString());
    }

    // 后端是宿主固定集：createByteSink 按 id 构造输出端，未知 id 报 ebackend。
    QString sinkErr;
    std::shared_ptr<IByteSink> sink = createByteSink(backendId, &sinkErr);
    if (!sink)
    {
        if (err)
            *err = sinkErr;
        return fail(QStringLiteral("ebackend"), sinkErr);
    }
    // 先打开输出端（建立目的地），再让成帧器往上写头。
    if (!sink->open(endpoint, &sinkErr))
    {
        if (err)
            *err = sinkErr;
        return fail(QStringLiteral("ebackend"), sinkErr);
    }

    auto rec = std::make_shared<Recorder>();
    rec->m_formatId = formatId;
    rec->m_backendId = backendId;
    rec->m_sink = sink;
    rec->m_packer = format->create();
    if (!rec->m_packer || !rec->m_packer->open(rec->m_sink, headerJson, err))
        return fail(QStringLiteral("eio"), err ? *err : QString());

    return rec;
}

bool Recorder::writeMessage(const QString &topic, const QByteArray &payload, quint64 timeNs, QString *err)
{
    if (m_packer)
        return m_packer->writeMessage(topic, payload, timeNs, err);
    if (err)
        *err = QStringLiteral("录制器未打开");
    return false;
}

bool Recorder::writeBytes(const QByteArray &data, QString *err)
{
    if (m_packer)
        return m_packer->writeBytes(data, err);
    if (err)
        *err = QStringLiteral("录制器未打开");
    return false;
}

bool Recorder::close(QString *err)
{
    bool ok = true;
    if (m_packer)
    {
        ok = m_packer->close(err);
        m_packer.reset();
    }
    if (m_sink)
    {
        ok = m_sink->close(err) && ok;
        m_sink.reset();
    }
    return ok;
}

bool Recorder::isOpen() const { return m_packer != nullptr && m_packer->isOpen(); }

qint64 Recorder::bytesWritten() const
{
    // 以输出端实际写入为准：raw/mcap 成帧器都把字节交给同一个 sink，file/udp 各自累加。
    return m_sink ? m_sink->bytesWritten() : 0;
}

} // namespace nextpilot::plotscope::rec

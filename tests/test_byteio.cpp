#include "doctest/doctest.h"

#include "FileInlet.h"
#include "FileOutlet.h"
#include "Inlet.h"
#include "Outlet.h"
#include "MemoryInlet.h"
#include "MemoryOutlet.h"
#include "StreamInlet.h"
#include "UdpInlet.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>

#include <functional>
#include <QTemporaryDir>
#include <QUdpSocket>

/*
 * 字节出入口家族验收（ps_inlet / ps_outlet）：
 *   - FileInlet：拉取语义，读到末尾 atEnd()=true，常驻内存与文件大小无关
 *   - StreamInlet：push→pull 顺序、上限丢最旧、暂停丢弃、关闭后读完缓冲才算末尾
 *   - UdpInlet：本地回环随机端口收发一条报文（不出外网）
 *   - FileOutlet：追加/覆盖写与 close 幂等；MemoryOutlet 回环
 */

using namespace nextpilot::plotscope::byteio;

namespace {

// doctest 主干不带 Qt 事件循环；UDP 回环要 readyRead 派发，这里造一个进程级 app。
QCoreApplication &ensureApp()
{
    static int argc = 1;
    static char name[] = "ps_test_byteio";
    static char *argv[] = {name, nullptr};
    static QCoreApplication app(argc, argv);
    return app;
}

// 等一趟事件循环：UDP 回环需要 readyRead 派发。
bool pumpUntil(const std::function<bool()> &done, int timeoutMs = 2000)
{
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < timeoutMs)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return done();
}

} // namespace

TEST_CASE("byteio: FileInlet 按块读到末尾")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("sample.ulg"));
    {
        FileOutlet outlet(path, false);
        REQUIRE(outlet.valid());
        const QByteArray payload = QStringLiteral("0123456789").repeated(100).toUtf8();
        CHECK(outlet.write(payload.constData(), payload.size()) == payload.size());
        outlet.close();
    }

    FileInlet inlet(path);
    REQUIRE(inlet.valid());
    CHECK(inlet.totalBytes() == 1000);
    QByteArray chunk;
    qint64 total = 0;
    while (!inlet.atEnd())
    {
        const qint64 n = inlet.readChunk(chunk, 64);
        REQUIRE(n >= 0);
        total += n;
        if (n == 0)
            break;
    }
    CHECK(total == 1000);
    CHECK(inlet.atEnd());
    CHECK(inlet.origin() == path);
}

TEST_CASE("byteio: FileInlet 打开不存在的文件给出原因")
{
    FileInlet inlet(QStringLiteral("no/such/file.ulg"));
    CHECK(!inlet.valid());
    CHECK(!inlet.error().isEmpty());
    CHECK(inlet.atEnd());
}

TEST_CASE("byteio: StreamInlet 先入先出，超上限丢最旧并计数")
{
    StreamInlet inlet(QStringLiteral("memory://stream"), 8);
    inlet.push(QByteArray("abcd"));
    inlet.push(QByteArray("efgh"));
    CHECK(inlet.pendingBytes() == 8);
    CHECK(inlet.totalBytes() == 8);
    CHECK(inlet.droppedBytes() == 0);

    // 再推 4 字节：上限 8 → 丢最旧的 "abcd"
    inlet.push(QByteArray("ijkl"));
    CHECK(inlet.pendingBytes() == 8);
    CHECK(inlet.droppedBytes() == 4);

    QByteArray out;
    const qint64 n = inlet.readChunk(out, 16);
    CHECK(n == 8);
    CHECK(out == QByteArray("efghijkl"));
    CHECK(inlet.pendingBytes() == 0);
    CHECK(!inlet.atEnd()); // 流没关，暂时没数据 ≠ 末尾
}

TEST_CASE("byteio: StreamInlet 暂停期丢字节，关闭后读完缓冲才算末尾")
{
    StreamInlet inlet(QStringLiteral("memory://stream"));
    inlet.push(QByteArray("keep"));
    inlet.setPaused(true);
    inlet.push(QByteArray("drop"));
    CHECK(inlet.droppedBytes() == 4);
    inlet.setPaused(false);

    inlet.push(QByteArray("tail"));
    inlet.closeInlet();
    CHECK(!inlet.atEnd()); // 还有 8 字节没读
    QByteArray out;
    CHECK(inlet.readChunk(out, 64) == 8);
    CHECK(out == QByteArray("keeptail"));
    CHECK(inlet.atEnd());
}

TEST_CASE("byteio: MemoryInlet 读空即末尾")
{
    MemoryInlet inlet(QByteArray("xyz"), QStringLiteral("mem://1"));
    CHECK(inlet.totalBytes() == 3);
    QByteArray out;
    CHECK(inlet.readChunk(out, 2) == 2);
    CHECK(out == QByteArray("xy"));
    CHECK(inlet.readChunk(out, 2) == 1);
    CHECK(inlet.atEnd());
    CHECK(inlet.readChunk(out, 2) == 0);
}

TEST_CASE("byteio: UdpInlet 本地回环收到一个数据报")
{
    ensureApp();
    UdpInlet inlet(QStringLiteral("127.0.0.1"), 0);
    REQUIRE(inlet.valid());
    REQUIRE(inlet.socket() != nullptr);
    const quint16 port = inlet.socket()->localPort();
    CHECK(port != 0);

    QUdpSocket sender;
    REQUIRE(sender.bind(QHostAddress::LocalHost, 0));
    const QByteArray payload("mavlink-bytes");
    CHECK(sender.writeDatagram(payload, QHostAddress::LocalHost, port) == payload.size());

    REQUIRE(pumpUntil([&inlet]() { return inlet.pendingBytes() >= 11; }));
    QByteArray out;
    CHECK(inlet.readChunk(out, 64) == payload.size());
    CHECK(out == payload);
    CHECK(inlet.lastSender().startsWith(QStringLiteral("127.0.0.1:")));
    CHECK(!inlet.atEnd()); // 流没关
}

TEST_CASE("byteio: FileOutlet 追加写 + 关闭幂等")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("rec.bin"));
    {
        FileOutlet first(path, true);
        REQUIRE(first.valid());
        CHECK(first.write("AAA", 3) == 3);
        first.close();
        first.close(); // 幂等
    }
    {
        FileOutlet second(path, true);
        REQUIRE(second.valid());
        CHECK(second.write("BBB", 3) == 3);
    }
    FileInlet check(path);
    REQUIRE(check.valid());
    CHECK(check.totalBytes() == 6);

    // 覆盖写清零
    FileOutlet overwrite(path, false);
    REQUIRE(overwrite.valid());
    CHECK(overwrite.write("Z", 1) == 1);
    overwrite.close();
    FileInlet again(path);
    CHECK(again.totalBytes() == 1);
}

TEST_CASE("byteio: MemoryOutlet 收字节，关闭后拒收")
{
    MemoryOutlet outlet;
    CHECK(outlet.write("ab", 2) == 2);
    CHECK(outlet.flush());
    CHECK(outlet.data() == QByteArray("ab"));
    outlet.close();
    CHECK(outlet.closed());
    CHECK(outlet.write("cd", 2) == 0);
}

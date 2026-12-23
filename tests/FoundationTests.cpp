#include "core/CommandStack.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/RationalTime.h"
#include "render/D3D11Backend.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace orstudio;

namespace {

class AddValueCommand final : public IUndoCommand {
public:
    AddValueCommand(int& target, int delta, QString label)
        : m_target(target), m_delta(delta), m_label(std::move(label)) {}
    QString label() const override { return m_label; }
    void redo() override { m_target += m_delta; }
    void undo() override { m_target -= m_delta; }
private:
    int& m_target;
    int m_delta;
    QString m_label;
};

} // namespace

class FoundationTests : public QObject {
    Q_OBJECT

private slots:
    void rationalTimeConversions() {
        const auto t1 = RationalTime::fromSeconds(2.5);
        QCOMPARE(t1.ticks, 150000LL);
        QCOMPARE(t1.toMilliseconds(), 2500LL);
        QCOMPARE(RationalTime::formatShort(RationalTime::fromSeconds(65).ticks), QStringLiteral("01:05"));
        QCOMPARE(RationalTime::formatTimecode(RationalTime::fromSeconds(9.5).ticks, 30, 1), QStringLiteral("00:00:09:15"));

        const auto f60 = RationalTime::fromFrames(120, 60, 1);
        QCOMPARE(f60.toFrames(60, 1), 120LL);
        QCOMPARE(f60.ticks, 120000LL);
    }

    void commandStackUndoRedo() {
        int val = 10;
        CommandStack stack;
        QVERIFY(!stack.canUndo());
        QVERIFY(!stack.isDirty());

        stack.push(std::make_unique<AddValueCommand>(val, 5, QStringLiteral("Add 5")));
        QCOMPARE(val, 15);
        QVERIFY(stack.isDirty());
        QCOMPARE(stack.undoText(), QStringLiteral("Add 5"));

        stack.push(std::make_unique<AddValueCommand>(val, 7, QStringLiteral("Add 7")));
        QCOMPARE(val, 22);
        stack.markClean();
        QVERIFY(!stack.isDirty());

        QVERIFY(stack.undo());
        QCOMPARE(val, 15);
        QVERIFY(stack.isDirty());
        QVERIFY(stack.canRedo());
        QCOMPARE(stack.redoText(), QStringLiteral("Add 7"));

        QVERIFY(stack.redo());
        QCOMPARE(val, 22);
        QVERIFY(!stack.isDirty());

        QVERIFY(stack.undo());
        stack.push(std::make_unique<AddValueCommand>(val, 1, QStringLiteral("Add 1")));
        QVERIFY(!stack.canRedo());
        QCOMPARE(val, 16);
    }

    void loggerWritesFile() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Logger::shutdown();
        Logger::initialize(dir.path());
        Logger::info(QStringLiteral("test"), QStringLiteral("hello or studio"));
        const QString path = Logger::logFilePath();
        Logger::shutdown();

        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString content = QString::fromUtf8(f.readAll());
        QVERIFY(content.contains(QStringLiteral("hello or studio")));
    }

    void hardwareAndD3D11Init() {
        HardwareInfo hw;
        hw.probe();
        QVERIFY(hw.logicalCores() >= 1);
        QVERIFY(hw.totalRamMB() > 0);
        QVERIFY(!hw.gpuList().isEmpty());

        D3D11Backend hwBackend;
        QVERIFY(hwBackend.initialize(-1, false));
        QVERIFY(hwBackend.capabilities().supportsHlslCompile);
        if (hwBackend.capabilities().supportsComputeShaders) {
            QVERIFY(hwBackend.runColorAdjustSelfTest());
        }
        hwBackend.shutdown();

        D3D11Backend swBackend;
        QVERIFY(swBackend.initialize(-1, true));
        QVERIFY(swBackend.capabilities().isSoftwareFallback);
        QVERIFY(swBackend.capabilities().supportsHlslCompile);
        QVERIFY(swBackend.runColorAdjustSelfTest());
        swBackend.shutdown();
    }
};

QTEST_GUILESS_MAIN(FoundationTests)
#include "FoundationTests.moc"

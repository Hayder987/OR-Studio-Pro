#include "core/CommandStack.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/RationalTime.h"
#include "media/MediaManager.h"
#include "project/ProjectModel.h"
#include "render/D3D11Backend.h"
#include "storage/StorageDb.h"
#include "timeline/TimelineModel.h"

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
        stack.push(std::make_unique<AddValueCommand>(val, 5, QStringLiteral("Add 5")));
        QCOMPARE(val, 15);
        QVERIFY(stack.isDirty());
        stack.push(std::make_unique<AddValueCommand>(val, 7, QStringLiteral("Add 7")));
        QCOMPARE(val, 22);
        stack.markClean();
        QVERIFY(!stack.isDirty());
        QVERIFY(stack.undo());
        QCOMPARE(val, 15);
        QVERIFY(stack.isDirty());
        QVERIFY(stack.redo());
        QCOMPARE(val, 22);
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
        QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("hello or studio")));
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
        QVERIFY(swBackend.runColorAdjustSelfTest());
        swBackend.shutdown();
    }

    void storageDbCrud() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("test.db"))));
        QVERIFY(db.upsertMediaCache({
            {QStringLiteral("filePath"), QStringLiteral("C:/media/v1.mp4")},
            {QStringLiteral("fileSize"), 12345LL},
            {QStringLiteral("mtimeMs"), 67890LL},
            {QStringLiteral("mediaType"), QStringLiteral("video")},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080}
        }));
        const QVariantMap hit = db.findMediaCache(QStringLiteral("C:/media/v1.mp4"), 12345LL, 67890LL);
        QCOMPARE(hit.value(QStringLiteral("width")).toInt(), 1920);
        QVERIFY(db.recordRecoveryEntry(QStringLiteral("p1"), QStringLiteral("Proj 1"),
                                       QStringLiteral("C:/p1.orsp"), QStringLiteral("C:/a1.orsp")));
        QCOMPARE(db.listRecoveryEntries().size(), 1);
        QVERIFY(db.removeRecoveryEntry(QStringLiteral("p1")));
        QCOMPARE(db.listRecoveryEntries().size(), 0);
        db.close();
    }

    void projectAndTimelineRoundTrip() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());
        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("proj.db"))));
        CommandStack stack;
        TimelineModel tl(&stack);
        ProjectModel proj(&stack, &tl, &db);

        QVERIFY(proj.createProject({
            {QStringLiteral("name"), QStringLiteral("Phase2Test")},
            {QStringLiteral("location"), dir.path()},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080},
            {QStringLiteral("fpsNum"), 30},
            {QStringLiteral("fpsDen"), 1}
        }));
        const QString savedPath = proj.projectPath();
        QVERIFY(QFile::exists(savedPath));

        const QString vTrk = tl.firstTrackIdByKind(QStringLiteral("video"));
        const QString cid = tl.addClip(vTrk, {
            {QStringLiteral("name"), QStringLiteral("clipA.mp4")},
            {QStringLiteral("kind"), QStringLiteral("video")},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 300000LL} // 5s
        });
        QVERIFY(!cid.isEmpty());
        tl.setPlayheadTicks(120000LL); // 2s
        QVERIFY(tl.splitClipAtPlayhead(cid));
        QCOMPARE(tl.rawTracks()[2].clips.size() + tl.rawTracks()[3].clips.size(), 2);

        // Undo split -> back to 1 clip, redo split -> 2 clips
        QVERIFY(stack.undo());
        QCOMPARE(tl.rawTracks()[2].clips.size() + tl.rawTracks()[3].clips.size(), 1);
        QVERIFY(stack.redo());
        QCOMPARE(tl.rawTracks()[2].clips.size() + tl.rawTracks()[3].clips.size(), 2);

        // Atomic save creates .bak backup
        QVERIFY(proj.saveProject());
        QVERIFY(QFile::exists(savedPath + QStringLiteral(".bak")));

        // Corrupt-file guard
        const QString badPath = dir.filePath(QStringLiteral("bad.orsp"));
        QFile bad(badPath);
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("{not valid json");
        bad.close();
        QVERIFY(!proj.openProject(badPath));

        // Reopen valid saved project
        ProjectModel proj2(&stack, &tl, &db);
        QVERIFY(proj2.openProject(savedPath));
        QCOMPARE(proj2.projectName(), QStringLiteral("Phase2Test"));
        QCOMPARE(tl.rawTracks()[2].clips.size() + tl.rawTracks()[3].clips.size(), 2);
        db.close();
    }

    void sampleMediaImportAssetsAndExtract() {
        const QString sampleDir = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media");
        if (!QDir(sampleDir).exists()) {
            QSKIP("sample-media directory not present");
        }
        HardwareInfo hw;
        hw.probe();
        if (hw.ffmpegPath().isEmpty() || hw.ffprobePath().isEmpty()) {
            QSKIP("ffmpeg/ffprobe not on PATH");
        }

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("m3.db"))));
        CommandStack stack;
        TimelineModel tl(&stack);
        ProjectModel proj(&stack, &tl, &db);
        QVERIFY(proj.createProject({
            {QStringLiteral("name"), QStringLiteral("Phase3SampleTest")},
            {QStringLiteral("location"), dir.path()},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080},
            {QStringLiteral("fpsNum"), 30},
            {QStringLiteral("fpsDen"), 1}
        }));

        MediaManager mm(&proj, &tl, &db, hw.ffmpegPath(), hw.ffprobePath());
        const int imported = mm.importFolder(sampleDir, false);
        QCOMPARE(imported, 11);

        // Duplicate import rejected
        QCOMPARE(mm.importFiles({sampleDir + QStringLiteral("/video-1.mp4")}), 0);

        mm.waitForIdle(45000);
        QCOMPARE(mm.pendingJobs(), 0);

        // Verify metadata accuracy across sample media
        const auto v1 = proj.findMediaByPath(sampleDir + QStringLiteral("/video-1.mp4"));
        QCOMPARE(v1.value(QStringLiteral("width")).toInt(), 1920);
        QCOMPARE(v1.value(QStringLiteral("height")).toInt(), 1080);
        QVERIFY(!v1.value(QStringLiteral("thumbnailPath")).toString().isEmpty());
        QVERIFY(QFile::exists(v1.value(QStringLiteral("thumbnailPath")).toString()));
        QVERIFY(v1.value(QStringLiteral("filmstripFrames")).toStringList().size() >= 6);
        QVERIFY(v1.value(QStringLiteral("waveformPeaks")).toList().size() >= 32);

        const auto v2 = proj.findMediaByPath(sampleDir + QStringLiteral("/video-2.mp4"));
        QCOMPARE(v2.value(QStringLiteral("videoCodec")).toString(), QStringLiteral("av1"));
        QCOMPARE(v2.value(QStringLiteral("pixFmt")).toString(), QStringLiteral("yuv420p10le"));
        QVERIFY(v2.value(QStringLiteral("filmstripFrames")).toStringList().size() >= 6);

        const auto img2 = proj.findMediaByPath(sampleDir + QStringLiteral("/images-2.jpg"));
        QCOMPARE(img2.value(QStringLiteral("width")).toInt(), 3213);
        QCOMPARE(img2.value(QStringLiteral("height")).toInt(), 5712);
        QVERIFY(QFile::exists(img2.value(QStringLiteral("thumbnailPath")).toString()));

        const auto avif = proj.findMediaByPath(sampleDir + QStringLiteral("/images-3.avif"));
        QVERIFY(QFile::exists(avif.value(QStringLiteral("thumbnailPath")).toString()));

        const auto mp3 = proj.findMediaByPath(sampleDir + QStringLiteral("/zzzz9999333.mp3"));
        QCOMPARE(mp3.value(QStringLiteral("sampleRate")).toInt(), 48000);
        QVERIFY(mp3.value(QStringLiteral("waveformPeaks")).toList().size() >= 32);

        const auto srt = proj.findMediaByPath(sampleDir + QStringLiteral("/sample-captions.srt"));
        QCOMPARE(srt.value(QStringLiteral("cueCount")).toInt(), 8);
        const auto vtt = proj.findMediaByPath(sampleDir + QStringLiteral("/sample-captions.vtt"));
        QCOMPARE(vtt.value(QStringLiteral("cueCount")).toInt(), 8);

        // Favorite toggle & timeline add + filmstrip serialization round-trip
        const QString v1Id = v1.value(QStringLiteral("id")).toString();
        QVERIFY(mm.toggleFavorite(v1Id));
        QVERIFY(proj.findMediaItem(v1Id).value(QStringLiteral("favorite")).toBool());

        mm.addMediaToTimeline(v1Id, 0LL, tl.firstTrackIdByKind(QStringLiteral("video")));
        const QString vClipId = tl.selectedClipId();
        QVERIFY(!vClipId.isEmpty());
        QVERIFY(tl.findClip(vClipId).value(QStringLiteral("filmstripFrames")).toStringList().size() >= 6);

        // Extract audio from video-1.mp4 onto audio track
        QVERIFY(mm.extractAudioFromSelectedClip());
        mm.waitForIdle(20000);
        bool foundExtractedWav = false;
        for (const auto& t : tl.rawTracks()) {
            if (t.kind != TrackKind::Audio) continue;
            for (const auto& c : t.clips) {
                if (c.sourcePath.endsWith(QStringLiteral(".wav")) && QFile::exists(c.sourcePath)) {
                    foundExtractedWav = true;
                    QCOMPARE(c.startTicks, 0LL);
                }
            }
        }
        QVERIFY(foundExtractedWav);

        // Save/reopen preserves filmstripFrames
        const QString projPath = proj.projectPath();
        QVERIFY(proj.saveProject());
        ProjectModel proj2(&stack, &tl, &db);
        QVERIFY(proj2.openProject(projPath));
        bool hasPersistedFilmstrip = false;
        for (const auto& t : tl.rawTracks()) {
            for (const auto& c : t.clips) {
                if (c.kind == QStringLiteral("video") && c.filmstripFrames.size() >= 6) {
                    hasPersistedFilmstrip = true;
                }
            }
        }
        QVERIFY(hasPersistedFilmstrip);

        // Proxy generation test on video-1.mp4 (fast ultrafast 540p)
        mm.generateProxyForMedia(v1Id);
        mm.waitForIdle(45000);
        const QString proxyPath = proj.findMediaItem(v1Id).value(QStringLiteral("proxyPath")).toString();
        QVERIFY(!proxyPath.isEmpty());
        QVERIFY(QFile::exists(proxyPath));
        QVERIFY(mm.toggleUseProxy(v1Id));
        QCOMPARE(mm.activePlaybackPath(v1Id), proxyPath);

        db.close();
    }
};

QTEST_GUILESS_MAIN(FoundationTests)
#include "FoundationTests.moc"

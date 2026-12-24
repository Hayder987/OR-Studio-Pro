#include "agent/AgentTerminalManager.h"
#include "agent/AppControlApi.h"
#include "ai/AiAnalyzer.h"
#include "audio/AudioEngine.h"
#include "color/ColorEngine.h"
#include "core/CommandStack.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/RationalTime.h"
#include "effects/EffectRegistry.h"
#include "export/ExportEngine.h"
#include "media/MediaManager.h"
#include "motion/SubtitleCodec.h"
#include "playback/PlaybackController.h"
#include "project/ProjectModel.h"
#include "render/D3D11Backend.h"
#include "storage/StorageDb.h"
#include "timeline/TimelineModel.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QImage>
#include <QProcess>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrl>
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
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());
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

    void timelineAdvancedToolsAndKeyframes() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("m4.db"))));
        CommandStack stack;
        TimelineModel tl(&stack);
        ProjectModel proj(&stack, &tl, &db);
        QVERIFY(proj.createProject({
            {QStringLiteral("name"), QStringLiteral("Phase4EngineTest")},
            {QStringLiteral("location"), dir.path()},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080},
            {QStringLiteral("fpsNum"), 30},
            {QStringLiteral("fpsDen"), 1}
        }));

        const QString vTrk = tl.firstTrackIdByKind(QStringLiteral("video"));
        const QString aTrk = tl.firstTrackIdByKind(QStringLiteral("audio"));
        const QString c1 = tl.addClip(vTrk, {
            {QStringLiteral("name"), QStringLiteral("A.mp4")},
            {QStringLiteral("kind"), QStringLiteral("video")},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 300000LL} // 5s
        });
        const QString c2 = tl.addClip(vTrk, {
            {QStringLiteral("name"), QStringLiteral("B.mp4")},
            {QStringLiteral("kind"), QStringLiteral("video")},
            {QStringLiteral("startTicks"), 300000LL},
            {QStringLiteral("durationTicks"), 300000LL} // 5s
        });
        const QString a1 = tl.addClip(aTrk, {
            {QStringLiteral("name"), QStringLiteral("AudioA.wav")},
            {QStringLiteral("kind"), QStringLiteral("audio")},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 300000LL}
        });

        // Roll edit shifts cut 5s -> 4s
        QVERIFY(tl.rollEdit(c1, c2, 240000LL));
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("durationTicks")).toLongLong(), 240000LL);
        QCOMPARE(tl.findClip(c2).value(QStringLiteral("startTicks")).toLongLong(), 240000LL);
        QCOMPARE(tl.findClip(c2).value(QStringLiteral("durationTicks")).toLongLong(), 360000LL);

        // Slip clip shifts sourceInTicks without changing timeline span
        QVERIFY(tl.slipClip(c2, 120000LL));
        QCOMPARE(tl.findClip(c2).value(QStringLiteral("startTicks")).toLongLong(), 240000LL);
        QVERIFY(tl.findClip(c2).value(QStringLiteral("sourceInTicks")).toLongLong() >= 60000LL);

        // Rate stretch doubles duration -> halves speed
        const double oldSpeed = tl.findClip(c1).value(QStringLiteral("speed")).toDouble();
        QVERIFY(tl.rateStretchClip(c1, 480000LL));
        QVERIFY(std::abs(tl.findClip(c1).value(QStringLiteral("speed")).toDouble() - (oldSpeed * 0.5)) < 0.02);
        QVERIFY(stack.undo()); // undo rate stretch to restore clean boundary

        // Link A/V and move together
        QVERIFY(tl.linkClips(c1, a1));
        QVERIFY(tl.moveClip(c1, 60000LL, false));
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("startTicks")).toLongLong(), 60000LL);
        QCOMPARE(tl.findClip(a1).value(QStringLiteral("startTicks")).toLongLong(), 60000LL);

        // Multi-select + group
        tl.selectClip(c1, false);
        tl.selectClip(c2, true);
        QCOMPARE(tl.selectedClipIds().size(), 2);
        const QString gid = tl.groupSelectedClips();
        QVERIFY(!gid.isEmpty());
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("groupId")).toString(), gid);
        QCOMPARE(tl.findClip(c2).value(QStringLiteral("groupId")).toString(), gid);

        // Keyframe interpolation (linear, ease_in, ease_out, ease_in_out, hold, bezier)
        QVERIFY(!tl.addOrUpdateKeyframe(c1, QStringLiteral("opacity"), 0LL, 0.0, QStringLiteral("linear")).isEmpty());
        QVERIFY(!tl.addOrUpdateKeyframe(c1, QStringLiteral("opacity"), 120000LL, 1.0, QStringLiteral("hold")).isEmpty());
        QVERIFY(!tl.addOrUpdateKeyframe(c1, QStringLiteral("opacity"), 240000LL, 0.5, QStringLiteral("linear")).isEmpty());
        // c1 starts at 60000 -> midpoint of [0..120000] rel is timelineTicks = 120000
        QVERIFY(std::abs(tl.evaluatePropertyAt(c1, QStringLiteral("opacity"), 120000LL) - 0.5) < 0.01);
        // Between rel 120000 and 240000 with hold easing -> stays at 1.0
        QVERIFY(std::abs(tl.evaluatePropertyAt(c1, QStringLiteral("opacity"), 240000LL) - 1.0) < 0.01);
        QVERIFY(std::abs(tl.evaluatePropertyAt(c1, QStringLiteral("opacity"), 300000LL) - 0.5) < 0.01);
        QVERIFY(TimelineModel::applyEasing(QStringLiteral("ease_in"), 0.5) < 0.5);
        QVERIFY(TimelineModel::applyEasing(QStringLiteral("ease_out"), 0.5) > 0.5);
        QVERIFY(std::abs(TimelineModel::applyEasing(QStringLiteral("bezier"), 0.5) - 0.5) < 0.05);

        // Copy / paste keyframes to c2
        tl.selectClip(c1, false);
        QCOMPARE(tl.copySelectedClipKeyframes(QStringLiteral("opacity")), 3);
        tl.selectClip(c2, false);
        QCOMPARE(tl.pasteKeyframesToSelectedClip(), 3);

        // Range In/Out + save/reopen exact round-trip
        tl.setPlayheadTicks(30000LL);
        tl.setInPointAtPlayhead();
        tl.setPlayheadTicks(210000LL);
        tl.setOutPointAtPlayhead();
        const QString pPath = proj.projectPath();
        QVERIFY(proj.saveProject());

        ProjectModel proj2(&stack, &tl, &db);
        QVERIFY(proj2.openProject(pPath));
        QCOMPARE(tl.inPointTicks(), 30000LL);
        QCOMPARE(tl.outPointTicks(), 210000LL);
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("keyframes")).toList().size(), 3);
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("linkedClipId")).toString(), a1);
        QCOMPARE(tl.findClip(c1).value(QStringLiteral("groupId")).toString(), gid);

        // Compound clip create + expand round-trip
        tl.selectClip(c1, false);
        tl.selectClip(c2, true);
        const QString compId = tl.createCompoundClipFromSelection(QStringLiteral("MainSeq"));
        QVERIFY(!compId.isEmpty());
        QCOMPARE(tl.findClip(compId).value(QStringLiteral("isCompound")).toBool(), true);
        QCOMPARE(tl.findClip(compId).value(QStringLiteral("nestedCount")).toInt(), 2);
        QVERIFY(tl.expandCompoundClip(compId));
        QVERIFY(!tl.findClip(c1).isEmpty());
        QVERIFY(!tl.findClip(c2).isEmpty());

        db.close();
    }

    void playbackAndD3D11ColorPass() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        // D3D11 GPU shader + CPU fallback equivalence test
        QImage src(32, 32, QImage::Format_RGBA8888);
        src.fill(QColor(64, 100, 140, 255));
        D3D11Backend::ColorAdjustParams gp{1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
        const QImage cpuImg = D3D11Backend::applyColorAdjustCpu(src, gp);
        QVERIFY(cpuImg.pixelColor(0, 0).red() > 120 && cpuImg.pixelColor(0, 0).red() < 136);

        D3D11Backend backend;
        QVERIFY(backend.initialize(-1, false));
        const QImage gpuImg = backend.applyColorAdjust(src, gp);
        QVERIFY(!gpuImg.isNull());
        QVERIFY(std::abs(gpuImg.pixelColor(0, 0).red() - cpuImg.pixelColor(0, 0).red()) <= 3);

        // PlaybackController active layer, z-order & frame-extract test on real sample-media
        const QString sampleDir = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media");
        if (!QDir(sampleDir).exists()) {
            backend.shutdown();
            QSKIP("sample-media directory not present");
        }
        HardwareInfo hw;
        hw.probe();
        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("m5.db"))));
        CommandStack stack;
        TimelineModel tl(&stack);
        ProjectModel proj(&stack, &tl, &db);
        proj.createProject({{QStringLiteral("name"), QStringLiteral("Phase5Test")}, {QStringLiteral("location"), dir.path()}});
        MediaManager mm(&proj, &tl, &db, hw.ffmpegPath(), hw.ffprobePath());
        QCOMPARE(mm.importFiles({
            sampleDir + QStringLiteral("/video-1.mp4"),
            sampleDir + QStringLiteral("/images-1.jpg"),
            sampleDir + QStringLiteral("/zzzz9999333.mp3")
        }), 3);
        mm.waitForIdle(30000);

        const QString vId = proj.findMediaByPath(sampleDir + QStringLiteral("/video-1.mp4")).value(QStringLiteral("id")).toString();
        const QString iId = proj.findMediaByPath(sampleDir + QStringLiteral("/images-1.jpg")).value(QStringLiteral("id")).toString();
        const QString aId = proj.findMediaByPath(sampleDir + QStringLiteral("/zzzz9999333.mp3")).value(QStringLiteral("id")).toString();
        mm.addMediaToTimeline(vId, 0LL, tl.firstTrackIdByKind(QStringLiteral("video")));
        const QString vClipId = tl.selectedClipId();
        mm.addMediaToTimeline(iId, 0LL, tl.firstTrackIdByKind(QStringLiteral("image")));
        mm.addMediaToTimeline(aId, 0LL, tl.firstTrackIdByKind(QStringLiteral("audio")));

        // Keyframe opacity 0.0 -> 1.0 over 2 seconds
        tl.addOrUpdateKeyframe(vClipId, QStringLiteral("opacity"), 0LL, 0.0, QStringLiteral("linear"));
        tl.addOrUpdateKeyframe(vClipId, QStringLiteral("opacity"), 120000LL, 1.0, QStringLiteral("linear"));

        PlaybackController pc(&tl, &proj, &mm, &backend, hw.ffmpegPath());
        pc.seekTicks(60000LL); // 1s
        // Even with image overlay on upper track, activeVideoClip remains video-1.mp4 and image sits above
        QCOMPARE(pc.activeVideoClip().value(QStringLiteral("id")).toString(), vClipId);
        QCOMPARE(pc.activeVisualAboveVideo().size(), 1);
        QVERIFY(std::abs(pc.activeVideoClip().value(QStringLiteral("evalOpacity")).toDouble() - 0.5) < 0.02);
        QCOMPARE(pc.activeAudioLayers().size(), 1);
        QVERIFY(pc.activeAudioLayers().first().toMap().value(QStringLiteral("effectiveGain")).toDouble() > 0.5);

        // Mute silences effective gain
        pc.setMuted(true);
        QCOMPARE(pc.activeAudioLayers().first().toMap().value(QStringLiteral("effectiveGain")).toDouble(), 0.0);
        pc.setMuted(false);

        // Extract graded real frame from video-1.mp4 via active D3D11 backend + CPU fallback check
        const QString framePngGpu = pc.extractGradedFrameSync(
            sampleDir + QStringLiteral("/video-1.mp4"), 2.0,
            {{QStringLiteral("kind"), QStringLiteral("video")}, {QStringLiteral("evalExposure"), 0.5}},
            480);
        QVERIFY(!framePngGpu.isEmpty());
        QVERIFY(QFile::exists(framePngGpu));

        backend.shutdown();
        const QString framePngCpu = pc.extractGradedFrameSync(
            sampleDir + QStringLiteral("/video-1.mp4"), 3.0,
            {{QStringLiteral("kind"), QStringLiteral("video")}, {QStringLiteral("evalExposure"), -0.4}},
            480);
        QVERIFY(!framePngCpu.isEmpty());
        QVERIFY(QFile::exists(framePngCpu));
        QCOMPARE(pc.lastGradeUsedGpu(), false);

        db.close();
    }

    void testPhase6EffectsColorAndSubtitles() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // 1. EffectRegistry catalog & FFmpeg filter builder
        EffectRegistry reg;
        QVERIFY(reg.effectSpecs().size() >= 10);
        QVERIFY(reg.transitionSpecs().size() >= 8);
        QJsonArray stack;
        stack.append(EffectRegistry::defaultEffectInstance(QStringLiteral("gaussian_blur")));
        stack.append(EffectRegistry::defaultEffectInstance(QStringLiteral("vignette")));
        QJsonObject disabled = EffectRegistry::defaultEffectInstance(QStringLiteral("flip_h"));
        disabled.insert(QStringLiteral("enabled"), false);
        stack.append(disabled);
        const QStringList filters = EffectRegistry::buildFfmpegVideoFilters(stack);
        QCOMPARE(filters.size(), 2);
        QVERIFY(filters[0].startsWith(QStringLiteral("gblur=")));
        QVERIFY(filters[1].startsWith(QStringLiteral("vignette=")));
        QCOMPARE(EffectRegistry::ffmpegXfadeName(QStringLiteral("dip_black")), QStringLiteral("fadeblack"));

        // 2. .cube 3D LUT generate / save / parse / apply + scopes
        const CubeLut3D lut = ColorEngine::generatePresetLut(QStringLiteral("teal_orange"), 9);
        QVERIFY(lut.isValid());
        const QString lutPath = dir.filePath(QStringLiteral("test_teal.cube"));
        QVERIFY(ColorEngine::saveCubeFile(lutPath, lut));
        const CubeLut3D reloaded = ColorEngine::parseCubeFile(lutPath);
        QVERIFY(reloaded.isValid());
        QCOMPARE(reloaded.size, 9);

        QImage testImg(32, 32, QImage::Format_RGBA8888);
        testImg.fill(QColor(80, 120, 180));
        ExtendedColorParams ep;
        ep.vibrance = 0.3f;
        const QImage graded = ColorEngine::applyGradeAndLutCpu(testImg, ep, &reloaded);
        QVERIFY(!graded.isNull());
        QVERIFY(graded.pixelColor(0, 0) != testImg.pixelColor(0, 0));

        const QVariantMap scopes = ColorEngine::computeScopes(graded);
        QCOMPARE(scopes.value(QStringLiteral("histL")).toList().size(), 64);
        QVERIFY(!scopes.value(QStringLiteral("vectorscope")).toList().isEmpty());

        // 3. SRT & VTT real Unicode (Bengali) parsing + round-trip export
        const QString sampleDir = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media");
        if (QDir(sampleDir).exists()) {
            const auto srtCues = SubtitleCodec::parseFile(sampleDir + QStringLiteral("/sample-captions.srt"));
            const auto vttCues = SubtitleCodec::parseFile(sampleDir + QStringLiteral("/sample-captions.vtt"));
            QCOMPARE(srtCues.size(), 8);
            QCOMPARE(vttCues.size(), 8);
            QCOMPARE(srtCues[0].text, vttCues[0].text);
            QVERIFY(srtCues[0].text.contains(QStringLiteral("নতুন")));

            CommandStack cs;
            TimelineModel tl(&cs);
            SubtitleCodec sc;
            QCOMPARE(sc.importToTimeline(&tl, sampleDir + QStringLiteral("/sample-captions.srt")), 8);
            const QString outSrt = dir.filePath(QStringLiteral("out.srt"));
            QVERIFY(sc.exportFromTimeline(&tl, outSrt, QStringLiteral("srt")));
            QCOMPARE(SubtitleCodec::parseFile(outSrt).size(), 8);

            // Verify FX stack & color persistence in clip JSON
            const QString firstClipId = tl.selectedClipId();
            QVERIFY(tl.addEffectToClip(firstClipId, EffectRegistry::defaultEffectInstance(QStringLiteral("sharpen")).toVariantMap()));
            QVERIFY(tl.updateClipProperty(firstClipId, QStringLiteral("lutPath"), lutPath));
            const QJsonObject saved = tl.toJson();
            TimelineModel tl2(&cs);
            tl2.loadFromJson(saved);
            QCOMPARE(tl2.findClip(firstClipId).value(QStringLiteral("lutPath")).toString(), lutPath);
            QCOMPARE(tl2.findClip(firstClipId).value(QStringLiteral("effects")).toList().size(), 1);
            QVERIFY(tl2.resetClipColor(firstClipId));
            QVERIFY(tl2.findClip(firstClipId).value(QStringLiteral("lutPath")).toString().isEmpty());
        }
    }

    void testPhase7AudioStudio() {
        // WASAPI enumeration must execute cleanly without crashing
        const auto outs = AudioEngine::enumerateWasapiDevices(false);
        const auto ins = AudioEngine::enumerateWasapiDevices(true);
        qInfo() << "WASAPI outputs:" << outs.size() << "inputs:" << ins.size();

        // FFmpeg audio FX filter chain builder
        QVariantMap params{
            {QStringLiteral("volume"), 1.25},
            {QStringLiteral("eqLow"), 4.0},
            {QStringLiteral("eqHigh"), -3.0},
            {QStringLiteral("compAmount"), 0.5},
            {QStringLiteral("denoiseAmount"), 0.4},
            {QStringLiteral("limiterEnabled"), true},
            {QStringLiteral("normalizeEnabled"), true},
            {QStringLiteral("fadeInSec"), 0.5},
            {QStringLiteral("fadeOutSec"), 1.0},
            {QStringLiteral("pan"), 0.4}
        };
        const QStringList af = AudioEngine::buildFfmpegAudioFilters(params, 1.0, 8.0);
        QVERIFY(af.size() >= 8);
        QVERIFY(af.join(QLatin1Char(',')).contains(QStringLiteral("equalizer=")));
        QVERIFY(af.join(QLatin1Char(',')).contains(QStringLiteral("acompressor=")));
        QVERIFY(af.join(QLatin1Char(',')).contains(QStringLiteral("alimiter=")));
        QVERIFY(af.join(QLatin1Char(',')).contains(QStringLiteral("afade=t=out:st=7.00:d=1.00")));

        // Clip audio FX JSON persistence round-trip
        CommandStack cs;
        TimelineModel tl(&cs);
        const QString aTrk = tl.firstTrackIdByKind(QStringLiteral("audio"));
        const QString cid = tl.addClip(aTrk, {{QStringLiteral("name"), QStringLiteral("vo")}, {QStringLiteral("kind"), QStringLiteral("audio")}, {QStringLiteral("durationTicks"), 300000LL}});
        QVERIFY(tl.updateClipProperty(cid, QStringLiteral("eqLow"), 3.5));
        QVERIFY(tl.updateClipProperty(cid, QStringLiteral("pan"), -0.5));
        QVERIFY(tl.updateClipProperty(cid, QStringLiteral("limiterEnabled"), true));
        TimelineModel tl2(&cs);
        tl2.loadFromJson(tl.toJson());
        const QVariantMap loaded = tl2.findClip(cid);
        QCOMPARE(loaded.value(QStringLiteral("eqLow")).toDouble(), 3.5);
        QCOMPARE(loaded.value(QStringLiteral("pan")).toDouble(), -0.5);
        QCOMPARE(loaded.value(QStringLiteral("limiterEnabled")).toBool(), true);
    }

    void testPhase8AiAndControlApi() {
        // 1. FFmpeg log parsers
        const auto scenes = AiAnalyzer::parseSceneTimestamps(QStringLiteral("pts_time:1.250000 n:3\npts_time:4.750000 n:4"));
        QCOMPARE(scenes.size(), 2);
        QVERIFY(std::abs(scenes[1] - 4.75) < 0.01);

        const auto silences = AiAnalyzer::parseSilenceRegions(
            QStringLiteral("silence_start: 1.0\nsilence_end: 2.5 | silence_duration: 1.5\nsilence_start: 5.2\nsilence_end: 6.0"));
        QCOMPARE(silences.size(), 2);
        QVERIFY(std::abs(silences[0].endSec - silences[0].startSec - 1.5) < 0.01);

        // 2. AppControlApi validation, undo/redo, destructive guard
        CommandStack cs;
        TimelineModel tl(&cs);
        ProjectModel proj(&cs, &tl, nullptr);
        proj.createProject({{QStringLiteral("name"), QStringLiteral("ApiTest")}});
        EffectRegistry fx;
        AiAnalyzer ai(&tl, QString());
        AppControlApi api(&cs, &proj, &tl, nullptr, nullptr, &fx, &ai);

        // Invalid JSON rejected
        const auto bad = QJsonDocument::fromJson(api.executeJson(QStringLiteral("{bad")).toUtf8()).object();
        QCOMPARE(bad.value(QStringLiteral("ok")).toBool(), false);

        // State query works
        const auto st = QJsonDocument::fromJson(api.executeJson(QStringLiteral("{\"action\":\"get_state\"}")).toUtf8()).object();
        QCOMPARE(st.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(st.value(QStringLiteral("state")).toObject().value(QStringLiteral("projectName")).toString(), QStringLiteral("ApiTest"));

        // Add title + effect via API
        const auto addRes = QJsonDocument::fromJson(
            api.executeJson(QStringLiteral("{\"action\":\"add_text_clip\",\"args\":{\"text\":\"Hello AI\",\"durationSec\":3}}")).toUtf8()).object();
        QCOMPARE(addRes.value(QStringLiteral("ok")).toBool(), true);
        const QString cid = addRes.value(QStringLiteral("clipId")).toString();
        QVERIFY(!cid.isEmpty());

        const auto fxRes = QJsonDocument::fromJson(
            api.executeJson(QStringLiteral("{\"action\":\"add_effect\",\"args\":{\"clipId\":\"%1\",\"effectId\":\"vignette\"}}").arg(cid)).toUtf8()).object();
        QCOMPARE(fxRes.value(QStringLiteral("ok")).toBool(), true);

        // Destructive action blocked without confirmation
        const auto blocked = QJsonDocument::fromJson(
            api.executeJson(QStringLiteral("{\"action\":\"delete_clip\"}"), false).toUtf8()).object();
        QCOMPARE(blocked.value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(blocked.value(QStringLiteral("requiresConfirmation")).toBool(), true);

        // Allowed when confirmed
        const auto delOk = QJsonDocument::fromJson(
            api.executeJson(QStringLiteral("{\"action\":\"delete_clip\"}"), true).toUtf8()).object();
        QCOMPARE(delOk.value(QStringLiteral("ok")).toBool(), true);

        // Undo restores deleted clip
        api.executeJson(QStringLiteral("{\"action\":\"undo\"}"));
        QVERIFY(!tl.findClip(cid).isEmpty());

        // Real silence detection check on sample-media/video-1.mp4 if FFmpeg present
        HardwareInfo hw;
        hw.probe();
        const QString sampleV1 = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media/video-1.mp4");
        if (!hw.ffmpegPath().isEmpty() && QFileInfo::exists(sampleV1)) {
            AiAnalyzer liveAi(&tl, hw.ffmpegPath());
            QVERIFY(liveAi.capabilities().value(QStringLiteral("sceneDetection")).toBool());
            const auto realScenes = liveAi.detectScenesSync(sampleV1, 0.30);
            qInfo() << "Detected scenes in video-1.mp4:" << realScenes.size();
        }

        // Terminal runtime discovery
        AgentTerminalManager term;
        QVERIFY(term.detectedRuntimes().size() >= 5);
    }

    void testPhase9RealExportAndVerify() {
        const QString sampleDir = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media");
        HardwareInfo hw;
        hw.probe();
        if (hw.ffmpegPath().isEmpty() || hw.ffprobePath().isEmpty() || !QDir(sampleDir).exists()) {
            QSKIP("FFmpeg or sample-media not available");
        }

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());
        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("exp.db"))));
        CommandStack cs;
        TimelineModel tl(&cs);
        ProjectModel proj(&cs, &tl, &db);
        proj.createProject({{QStringLiteral("name"), QStringLiteral("ExportTest")}, {QStringLiteral("location"), dir.path()}});
        MediaManager mm(&proj, &tl, &db, hw.ffmpegPath(), hw.ffprobePath());
        QCOMPARE(mm.importFiles({
            sampleDir + QStringLiteral("/video-1.mp4"),
            sampleDir + QStringLiteral("/images-1.jpg"),
            sampleDir + QStringLiteral("/zzzz9999333.mp3")
        }), 3);
        mm.waitForIdle(30000);

        const QString vId = proj.findMediaByPath(sampleDir + QStringLiteral("/video-1.mp4")).value(QStringLiteral("id")).toString();
        const QString iId = proj.findMediaByPath(sampleDir + QStringLiteral("/images-1.jpg")).value(QStringLiteral("id")).toString();
        const QString aId = proj.findMediaByPath(sampleDir + QStringLiteral("/zzzz9999333.mp3")).value(QStringLiteral("id")).toString();
        mm.addMediaToTimeline(vId, 0LL, tl.firstTrackIdByKind(QStringLiteral("video")));
        const QString vClipId = tl.selectedClipId();
        tl.trimClipRight(vClipId, 180000LL); // 3.0s
        tl.updateClipProperty(vClipId, QStringLiteral("exposure"), 0.25);
        tl.updateClipProperty(vClipId, QStringLiteral("temperature"), 0.15);
        tl.addEffectToClip(vClipId, EffectRegistry::defaultEffectInstance(QStringLiteral("vignette")).toVariantMap());
        mm.addMediaToTimeline(iId, 0LL, tl.firstTrackIdByKind(QStringLiteral("image")));
        tl.trimClipRight(tl.selectedClipId(), 120000LL); // 2.0s overlay
        tl.updateClipProperty(tl.selectedClipId(), QStringLiteral("scale"), 0.35);
        tl.updateClipProperty(tl.selectedClipId(), QStringLiteral("opacity"), 0.85);
        mm.addMediaToTimeline(aId, 0LL, tl.firstTrackIdByKind(QStringLiteral("audio")));
        tl.trimClipRight(tl.selectedClipId(), 180000LL); // 3.0s
        tl.updateClipProperty(tl.selectedClipId(), QStringLiteral("speed"), 1.25);
        tl.addClip(tl.firstTrackIdByKind(QStringLiteral("text")), {
            {QStringLiteral("name"), QStringLiteral("Export Title")},
            {QStringLiteral("kind"), QStringLiteral("text")},
            {QStringLiteral("textContent"), QStringLiteral("OR Studio Pro Export")},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 120000LL}
        });

        ExportEngine exp(&tl, &proj, hw.ffmpegPath(), hw.ffprobePath());
        QVERIFY(!exp.availableEncoders().isEmpty());
        QVERIFY(!exp.availableAudioCodecs().isEmpty());
        QStringList encIds;
        for (const auto& ev : exp.availableEncoders()) encIds << ev.toMap().value(QStringLiteral("id")).toString();
        qInfo() << "Verified usable encoders:" << encIds;
        QVERIFY(encIds.contains(QStringLiteral("libx264")));

        // Verify transition filter compilation + real export on video track
        tl.selectClip(vClipId);
        tl.addTransitionAtSelectedCut(QStringLiteral("dip_black"), QStringLiteral("Dip Black"), 0.6);

        // Also test reopening exported MP4 via MediaManager!
        ExportJobSpec job;
        job.id = QStringLiteral("qa9");
        job.outputPath = dir.filePath(QStringLiteral("qa_phase9_export.mp4"));
        job.container = QStringLiteral("mp4");
        job.videoEncoder = QStringLiteral("libx264");
        job.audioCodec = QStringLiteral("aac");
        job.width = 640;
        job.height = 360;
        job.fpsNum = 30;
        job.crf = 24;
        job.burnSubtitles = true;

        QVariantMap probe;
        QString err;
        const bool ok = exp.exportSyncAndVerify(job, &probe, &err);
        if (!ok) qWarning() << "Export failed:" << err;
        QVERIFY(ok);
        QVERIFY(probe.value(QStringLiteral("hasVideo")).toBool());
        QVERIFY(probe.value(QStringLiteral("hasAudio")).toBool());
        QCOMPARE(probe.value(QStringLiteral("videoCodec")).toString(), QStringLiteral("h264"));
        QCOMPARE(probe.value(QStringLiteral("audioCodec")).toString(), QStringLiteral("aac"));
        QCOMPARE(probe.value(QStringLiteral("width")).toInt(), 640);
        QCOMPARE(probe.value(QStringLiteral("height")).toInt(), 360);
        QVERIFY(probe.value(QStringLiteral("durationSec")).toDouble() >= 2.8);
        QVERIFY(probe.value(QStringLiteral("durationSec")).toDouble() <= 3.5);
        QCOMPARE(mm.importFiles({job.outputPath}), 1);
        mm.waitForIdle(15000);
        QCOMPARE(proj.findMediaByPath(job.outputPath).value(QStringLiteral("videoCodec")).toString(), QStringLiteral("h264"));
        qInfo() << "Verified real export MP4 & re-import:" << probe;
        db.close();
    }

    void testUpgradeEffectsAndTransitionsWithFfmpeg() {
        EffectRegistry reg;
        QCOMPARE(reg.effectSpecs().size(), 30);
        QCOMPARE(reg.transitionSpecs().size(), 30);

        HardwareInfo hw;
        hw.probe();
        if (hw.ffmpegPath().isEmpty()) {
            QSKIP("ffmpeg not on PATH");
        }

        auto runFfmpeg = [&](const QStringList& args, QString* errOut) -> bool {
            QProcess p;
            p.start(hw.ffmpegPath(), args);
            if (!p.waitForFinished(15000)) {
                p.kill();
                if (errOut) *errOut = QStringLiteral("timeout");
                return false;
            }
            if (p.exitCode() != 0) {
                if (errOut) *errOut = QString::fromUtf8(p.readAllStandardError()).right(400);
                return false;
            }
            return true;
        };

        // Test all 30 effects against REAL FFmpeg 9.x
        QStringList failedFx;
        for (const auto& spec : reg.effectSpecs()) {
            QJsonArray arr;
            arr.append(EffectRegistry::defaultEffectInstance(spec.id));
            const QString chain = EffectRegistry::buildFfmpegVideoFilterChain(arr, QStringLiteral("t"));
            QString err;
            const bool ok = runFfmpeg({
                QStringLiteral("-v"), QStringLiteral("error"),
                QStringLiteral("-f"), QStringLiteral("lavfi"),
                QStringLiteral("-i"), QStringLiteral("testsrc=size=160x90:rate=10:duration=0.3"),
                QStringLiteral("-vf"), chain,
                QStringLiteral("-frames:v"), QStringLiteral("2"),
                QStringLiteral("-f"), QStringLiteral("null"), QStringLiteral("-")
            }, &err);
            if (!ok) {
                failedFx << QStringLiteral("%1 (%2): %3").arg(spec.id, chain, err.simplified());
            }
        }
        if (!failedFx.isEmpty()) qWarning() << "Failed effects:" << failedFx;
        QVERIFY2(failedFx.isEmpty(), qPrintable(failedFx.join(QStringLiteral("\n"))));

        // Test all 30 transitions via FFmpeg xfade
        QStringList failedTr;
        for (const auto& tr : reg.transitionSpecs()) {
            const QString xname = EffectRegistry::ffmpegXfadeName(tr.id);
            const QString graph = QStringLiteral("[0:v]setsar=1[a];[1:v]setsar=1[b];[a][b]xfade=transition=%1:duration=0.2:offset=0.2[v]").arg(xname);
            QString err;
            const bool ok = runFfmpeg({
                QStringLiteral("-v"), QStringLiteral("error"),
                QStringLiteral("-f"), QStringLiteral("lavfi"),
                QStringLiteral("-i"), QStringLiteral("color=c=blue:size=160x90:rate=10:duration=0.4"),
                QStringLiteral("-f"), QStringLiteral("lavfi"),
                QStringLiteral("-i"), QStringLiteral("color=c=red:size=160x90:rate=10:duration=0.4"),
                QStringLiteral("-filter_complex"), graph,
                QStringLiteral("-map"), QStringLiteral("[v]"),
                QStringLiteral("-frames:v"), QStringLiteral("3"),
                QStringLiteral("-f"), QStringLiteral("null"), QStringLiteral("-")
            }, &err);
            if (!ok) {
                failedTr << QStringLiteral("%1 (xfade=%2): %3").arg(tr.id, xname, err.simplified());
            }
        }
        if (!failedTr.isEmpty()) qWarning() << "Failed transitions:" << failedTr;
        QVERIFY2(failedTr.isEmpty(), qPrintable(failedTr.join(QStringLiteral("\n"))));
    }

    void testUpgradeTitlesStickersMasksAndAudio() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        SubtitleCodec sc;
        QCOMPARE(sc.titleTemplatesVariant().size(), 30);
        QCOMPARE(sc.stickerPresetsVariant().size(), 30);

        // User text preset save / list / remove
        QVERIFY(sc.saveUserTextPreset(QStringLiteral("QA_Neon"), {{QStringLiteral("textColor"), QStringLiteral("#38BDF8")}}));
        QVERIFY(!sc.listUserTextPresets().isEmpty());
        QVERIFY(sc.removeUserTextPreset(QStringLiteral("QA_Neon")));

        // Styled text PNG rendering with gradient & shadow
        ClipItem textClip;
        textClip.kind = QStringLiteral("text");
        textClip.textContent = QStringLiteral("OR Studio Pro Title");
        textClip.textFontSize = 54;
        textClip.textGradientEnabled = true;
        textClip.textGradientStart = QStringLiteral("#FFFFFF");
        textClip.textGradientEnd = QStringLiteral("#38BDF8");
        textClip.textAnimationIn = QStringLiteral("fade");
        textClip.durationTicks = 180000;
        const QString textPng = dir.filePath(QStringLiteral("styled_title.png"));
        QVERIFY(!SubtitleCodec::renderStyledTextPng(textClip, 640, 360, textPng, 1.0).isEmpty());
        QVERIFY(QFile::exists(textPng));
        QImage tImg(textPng);
        QCOMPARE(tImg.width(), 640);
        QCOMPARE(tImg.height(), 360);

        // All 30 SVG stickers generate & first/last rasterize to non-empty PNGs
        const auto stickers = sc.stickerPresetsVariant();
        for (int i = 0; i < stickers.size(); ++i) {
            const QString sid = stickers[i].toMap().value(QStringLiteral("id")).toString();
            const QString svgPath = sc.generateStickerSvg(sid);
            QVERIFY2(!svgPath.isEmpty() && QFile::exists(svgPath), qPrintable(sid));
            if (i == 0 || i == 15 || i == 29) {
                const QString pngPath = sc.rasterizeStickerPng(svgPath, 256, 256);
                QVERIFY2(!pngPath.isEmpty() && QFile::exists(pngPath), qPrintable(sid));
                QImage sImg(pngPath);
                QCOMPARE(sImg.width(), 256);
                QCOMPARE(sImg.height(), 256);
            }
        }

        // All 10 shape masks + custom polygon render real alpha PNGs
        const QStringList shapes = {
            QStringLiteral("rect"), QStringLiteral("rounded_rect"), QStringLiteral("circle"),
            QStringLiteral("ellipse"), QStringLiteral("triangle"), QStringLiteral("diamond"),
            QStringLiteral("hexagon"), QStringLiteral("star"), QStringLiteral("heart"),
            QStringLiteral("custom")
        };
        for (const QString& sh : shapes) {
            ClipItem mc;
            mc.maskShape = sh;
            mc.maskWidth = 0.6;
            mc.maskHeight = 0.6;
            mc.maskCustomPoints = QStringLiteral("0.5,0.1;0.9,0.5;0.5,0.9;0.1,0.5");
            const QString maskPath = dir.filePath(QStringLiteral("mask_%1.png").arg(sh));
            QVERIFY(!SubtitleCodec::renderMaskAlphaPng(mc, 128, 128, maskPath).isEmpty());
            QImage mImg(maskPath);
            QVERIFY(!mImg.isNull());
            // Center should be inside (bright), top-left corner outside (dark)
            QVERIFY2(qRed(mImg.pixel(64, 64)) > 200, qPrintable(sh));
            QVERIFY2(qRed(mImg.pixel(2, 2)) < 30, qPrintable(sh));
        }

        // Advanced audio filters
        const QStringList af = AudioEngine::buildFfmpegAudioFilters({
            {QStringLiteral("volume"), 1.1},
            {QStringLiteral("eqMid"), 3.0},
            {QStringLiteral("eqMidFreq"), 1500.0},
            {QStringLiteral("highPassHz"), 90.0},
            {QStringLiteral("lowPassHz"), 12000.0},
            {QStringLiteral("voiceEnhance"), 0.5},
            {QStringLiteral("pitchSemitones"), 2.0},
            {QStringLiteral("monoDownmix"), true},
            {QStringLiteral("limiterEnabled"), true}
        }, 1.0, 5.0);
        const QString joined = af.join(QLatin1Char(','));
        QVERIFY(joined.contains(QStringLiteral("highpass=")));
        QVERIFY(joined.contains(QStringLiteral("lowpass=")));
        QVERIFY(joined.contains(QStringLiteral("equalizer=f=1500")));
        QVERIFY(joined.contains(QStringLiteral("alimiter=")));
        QVERIFY(joined.contains(QStringLiteral("asetrate=")));
    }

    void testUpgradeProject20TracksAndAgentBridge() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        // URL path normalization
        const QString norm = ProjectModel::normalizeLocalPath(QStringLiteral("file:///C:/Users/Test%20User/demo.orsp"));
        QVERIFY(norm.contains(QStringLiteral("Test User/demo.orsp")));
        QVERIFY(!norm.startsWith(QStringLiteral("file:")));

        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("upg.db"))));
        CommandStack cs;
        TimelineModel tl(&cs);
        ProjectModel proj(&cs, &tl, &db);
        QVERIFY(proj.createProject({{QStringLiteral("name"), QStringLiteral("Track20Test")}, {QStringLiteral("location"), dir.path()}}));

        // Add tracks up to hard cap of 20
        while (tl.trackCount() < TimelineModel::kMaxTracks) {
            QVERIFY(!tl.addTrack(QStringLiteral("video")).isEmpty());
        }
        QCOMPARE(tl.trackCount(), 20);
        QVERIFY(tl.addTrack(QStringLiteral("video")).isEmpty()); // 21st rejected

        // Remove 1 track so addTrackRelative succeeds
        const QString removable = tl.rawTracks().first().id;
        QVERIFY(tl.removeTrack(removable));
        const QString mainV = tl.firstTrackIdByKind(QStringLiteral("video"));
        const QString aboveId = tl.addTrackRelative(mainV, QStringLiteral("text"), true, QStringLiteral("Overlay Title"));
        QVERIFY(!aboveId.isEmpty());
        QVERIFY(tl.renameTrack(aboveId, QStringLiteral("Hero Titles")));
        QCOMPARE(tl.trackCount(), 20);

        // Effect select, copy/paste, fx: keyframe evaluation
        const QString c1 = tl.addClip(mainV, {{QStringLiteral("name"), QStringLiteral("A")}, {QStringLiteral("kind"), QStringLiteral("video")}, {QStringLiteral("startTicks"), 0LL}, {QStringLiteral("durationTicks"), 120000LL}});
        const QString c2 = tl.addClip(mainV, {{QStringLiteral("name"), QStringLiteral("B")}, {QStringLiteral("kind"), QStringLiteral("video")}, {QStringLiteral("startTicks"), 120000LL}, {QStringLiteral("durationTicks"), 120000LL}});
        QVERIFY(tl.addEffectToClip(c1, EffectRegistry::defaultEffectInstance(QStringLiteral("glow")).toVariantMap()));
        const auto fxList = tl.findClip(c1).value(QStringLiteral("effects")).toList();
        const QString fxInstId = fxList.first().toMap().value(QStringLiteral("instanceId")).toString();
        tl.selectEffectOnClip(c1, fxInstId);
        QCOMPARE(tl.selectedEffectInstanceId(), fxInstId);
        const QString fxKeyProp = QStringLiteral("fx:%1:intensity").arg(fxInstId);
        QVERIFY(!tl.addOrUpdateKeyframe(c1, fxKeyProp, 0LL, 0.2, QStringLiteral("linear")).isEmpty());
        QVERIFY(!tl.addOrUpdateKeyframe(c1, fxKeyProp, 60000LL, 0.8, QStringLiteral("linear")).isEmpty());
        QVERIFY(std::abs(tl.evaluatePropertyAt(c1, fxKeyProp, 30000LL) - 0.5) < 0.02);

        tl.selectClip(c1, false);
        QCOMPARE(tl.copySelectedClipEffects(), 1);
        tl.selectClip(c2, false);
        QCOMPARE(tl.pasteEffectsToSelectedClip(), 1);
        QCOMPARE(tl.findClip(c2).value(QStringLiteral("effects")).toList().size(), 1);

        // Transition move / resize / replace / toggle / remove
        const QString trId = tl.addTransitionAtSelectedCut(QStringLiteral("cross_dissolve"), QStringLiteral("Cross Dissolve"), 0.8);
        QVERIFY(!trId.isEmpty());
        QVERIFY(tl.replaceTransition(trId, QStringLiteral("iris_circle"), QStringLiteral("Iris Circle")));
        QCOMPARE(tl.selectedTransitionVariant().value(QStringLiteral("type")).toString(), QStringLiteral("iris_circle"));
        QVERIFY(tl.toggleTransitionEnabled(trId));
        QCOMPARE(tl.selectedTransitionVariant().value(QStringLiteral("enabled")).toBool(), false);
        QVERIFY(tl.resizeTransition(trId, 100000LL, 72000LL));
        QVERIFY(tl.removeTransition(trId));

        // Loopback Agent HTTP/JSON bridge auth & execution
        EffectRegistry fxReg;
        AiAnalyzer ai(&tl, QString());
        AppControlApi api(&cs, &proj, &tl, nullptr, nullptr, &fxReg, &ai);
        AgentTerminalManager term;
        term.attachControlApi(&api);
        QVERIFY(term.bridgeRunning());
        const quint16 port = static_cast<quint16>(QUrl(term.bridgeUrl()).port());

        auto httpReq = [&](const QByteArray& raw) -> QByteArray {
            QTcpSocket sock;
            QByteArray resp;
            bool done = false;
            QObject::connect(&sock, &QTcpSocket::connected, &sock, [&]() {
                sock.write(raw);
                sock.flush();
            });
            QObject::connect(&sock, &QTcpSocket::readyRead, &sock, [&]() {
                resp.append(sock.readAll());
            });
            QObject::connect(&sock, &QTcpSocket::disconnected, &sock, [&]() {
                done = true;
            });
            sock.connectToHost(QHostAddress::LocalHost, port);
            QElapsedTimer timer;
            timer.start();
            while (!done && timer.elapsed() < 3000) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            }
            return resp;
        };

        // Missing token -> 401
        const QByteArray unauth = httpReq("GET /state HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
        QVERIFY(unauth.contains("401 Unauthorized"));

        // Valid token -> 200 GET /state
        const QByteArray authedState = httpReq(
            QStringLiteral("GET /state HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer %1\r\n\r\n")
                .arg(term.bridgeToken()).toUtf8());
        QVERIFY(authedState.contains("200 OK"));
        QVERIFY(authedState.contains("Track20Test"));

        // Valid token -> POST /execute add_marker
        const QByteArray body = R"({"action":"add_marker","args":{"label":"BridgeBeat"}})";
        const QByteArray execResp = httpReq(
            QStringLiteral("POST /execute HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer %1\r\nContent-Length: %2\r\n\r\n")
                .arg(term.bridgeToken()).arg(body.size()).toUtf8() + body);
        QVERIFY(execResp.contains("200 OK"));
        QVERIFY(execResp.contains("\"ok\":true"));

        // Destructive blocked by default
        const QByteArray delBody = R"({"action":"delete_clip"})";
        const QByteArray delBlocked = httpReq(
            QStringLiteral("POST /execute HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer %1\r\nContent-Length: %2\r\n\r\n")
                .arg(term.bridgeToken()).arg(delBody.size()).toUtf8() + delBody);
        QVERIFY(delBlocked.contains("requiresConfirmation"));

        term.stopBridge();
        db.close();
    }

    void testUpgradeParityExportWithStickerMaskAndXfade() {
        const QString sampleDir = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media");
        HardwareInfo hw;
        hw.probe();
        if (hw.ffmpegPath().isEmpty() || hw.ffprobePath().isEmpty() || !QDir(sampleDir).exists()) {
            QSKIP("FFmpeg or sample-media not available");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());
        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("par.db"))));
        CommandStack cs;
        TimelineModel tl(&cs);
        ProjectModel proj(&cs, &tl, &db);
        proj.createProject({{QStringLiteral("name"), QStringLiteral("ParityExport")}, {QStringLiteral("location"), dir.path()}});
        MediaManager mm(&proj, &tl, &db, hw.ffmpegPath(), hw.ffprobePath());
        QCOMPARE(mm.importFiles({
            sampleDir + QStringLiteral("/video-1.mp4"),
            sampleDir + QStringLiteral("/images-1.jpg")
        }), 2);
        mm.waitForIdle(30000);

        const QString vId = proj.findMediaByPath(sampleDir + QStringLiteral("/video-1.mp4")).value(QStringLiteral("id")).toString();
        const QString iId = proj.findMediaByPath(sampleDir + QStringLiteral("/images-1.jpg")).value(QStringLiteral("id")).toString();
        const QString vTrk = tl.firstTrackIdByKind(QStringLiteral("video"));
        mm.addMediaToTimeline(vId, 0LL, vTrk);
        const QString vc1 = tl.selectedClipId();
        tl.trimClipRight(vc1, 120000LL); // 2.0s
        mm.addMediaToTimeline(vId, 120000LL, vTrk);
        const QString vc2 = tl.selectedClipId();
        tl.trimClipRight(vc2, 120000LL); // 2.0s
        tl.selectClip(vc1, false);
        tl.addTransitionAtSelectedCut(QStringLiteral("wipe_left"), QStringLiteral("Wipe Left"), 0.5);

        // Masked image overlay
        mm.addMediaToTimeline(iId, 0LL, tl.firstTrackIdByKind(QStringLiteral("image")));
        const QString ic = tl.selectedClipId();
        tl.trimClipRight(ic, 150000LL);
        tl.updateClipProperty(ic, QStringLiteral("scale"), 0.45);
        tl.updateClipProperty(ic, QStringLiteral("maskShape"), QStringLiteral("star"));
        tl.updateClipProperty(ic, QStringLiteral("borderWidth"), 3.0);

        // Colorful animated SVG sticker overlay
        SubtitleCodec sc;
        const QString sid = sc.stickerPresetsVariant().first().toMap().value(QStringLiteral("id")).toString();
        const QString svgPath = sc.generateStickerSvg(sid);
        QVERIFY(!svgPath.isEmpty());
        tl.addClip(tl.firstTrackIdByKind(QStringLiteral("image")), {
            {QStringLiteral("name"), QStringLiteral("StickerQA")},
            {QStringLiteral("kind"), QStringLiteral("image")},
            {QStringLiteral("sourcePath"), svgPath},
            {QStringLiteral("stickerId"), sid},
            {QStringLiteral("startTicks"), 30000LL},
            {QStringLiteral("durationTicks"), 120000LL}
        });

        // Styled text template overlay
        tl.addClip(tl.firstTrackIdByKind(QStringLiteral("text")), {
            {QStringLiteral("name"), QStringLiteral("Parity Title")},
            {QStringLiteral("kind"), QStringLiteral("text")},
            {QStringLiteral("textContent"), QStringLiteral("PARITY QA 2026")},
            {QStringLiteral("textGradientEnabled"), true},
            {QStringLiteral("textFontSize"), 52},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 180000LL}
        });

        ExportEngine exp(&tl, &proj, hw.ffmpegPath(), hw.ffprobePath());
        ExportJobSpec job;
        job.id = QStringLiteral("parity");
        job.outputPath = dir.filePath(QStringLiteral("parity_qa.mp4"));
        job.container = QStringLiteral("mp4");
        job.videoEncoder = QStringLiteral("libx264");
        job.audioCodec = QStringLiteral("aac");
        job.width = 640;
        job.height = 360;
        job.fpsNum = 30;
        job.crf = 23;
        QVariantMap probe;
        QString err;
        const bool ok = exp.exportSyncAndVerify(job, &probe, &err);
        if (!ok) qWarning() << "Parity export failed:" << err;
        QVERIFY2(ok, qPrintable(err));
        QVERIFY(probe.value(QStringLiteral("hasVideo")).toBool());
        QCOMPARE(probe.value(QStringLiteral("width")).toInt(), 640);
        QCOMPARE(probe.value(QStringLiteral("height")).toInt(), 360);
        QVERIFY(probe.value(QStringLiteral("durationSec")).toDouble() >= 3.0);

        // Save persistent QA artifact frame grab in scratch for visual inspection
        const QString outDir = QStringLiteral("C:/Users/hayde/.gemini/antigravity-cli/brain/861bd113-a9af-4311-ad50-5c9ce251875d/scratch");
        QDir().mkpath(outDir);
        QFile::copy(job.outputPath, outDir + QStringLiteral("/parity_qa.mp4"));
        QProcess grab;
        grab.start(hw.ffmpegPath(), {
            QStringLiteral("-y"), QStringLiteral("-ss"), QStringLiteral("1.1"),
            QStringLiteral("-i"), job.outputPath,
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            outDir + QStringLiteral("/parity_frame_1_1s.png")
        });
        grab.waitForFinished(10000);
        QProcess grab2;
        grab2.start(hw.ffmpegPath(), {
            QStringLiteral("-y"), QStringLiteral("-ss"), QStringLiteral("1.9"),
            QStringLiteral("-i"), job.outputPath,
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            outDir + QStringLiteral("/parity_frame_transition.png")
        });
        grab2.waitForFinished(10000);
        db.close();
    }

    void testRecoveryAndRelink() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("ORSTUDIO_TEST_DATA_DIR", dir.path().toUtf8());

        StorageDb db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("rec.db"))));
        CommandStack stack;
        TimelineModel tl(&stack);
        ProjectModel proj(&stack, &tl, &db);
        HardwareInfo hw;
        hw.probe();

        QVERIFY(proj.createProject({
            {QStringLiteral("name"), QStringLiteral("RecoveryQA")},
            {QStringLiteral("location"), dir.path()},
            {QStringLiteral("width"), 1280},
            {QStringLiteral("height"), 720}
        }));
        const QString savedPath = proj.projectPath();
        const QString vTrk = tl.firstTrackIdByKind(QStringLiteral("video"));
        const QString c1 = tl.addClip(vTrk, {
            {QStringLiteral("name"), QStringLiteral("OriginalClip")},
            {QStringLiteral("kind"), QStringLiteral("video")},
            {QStringLiteral("startTicks"), 0LL},
            {QStringLiteral("durationTicks"), 180000LL}
        });
        QVERIFY(!c1.isEmpty());
        QVERIFY(stack.isDirty());

        // Exit preservation writes atomic autosave & recovery entry
        proj.preserveRecoveryOnExit();
        const QVariantList recList = proj.recoveryEntriesVariant();
        QCOMPARE(recList.size(), 1);
        const QString recId = recList.first().toMap().value(QStringLiteral("projectId")).toString();
        QVERIFY(!recId.isEmpty());

        // Recover into a fresh ProjectModel instance (without overwriting savedPath)
        CommandStack stack2;
        TimelineModel tl2(&stack2);
        ProjectModel proj2(&stack2, &tl2, &db);
        MediaManager mm2(&proj2, &tl2, &db, hw.ffmpegPath(), hw.ffprobePath());
        QVERIFY(proj2.recoverProject(recId));
        QCOMPARE(proj2.projectName(), QStringLiteral("RecoveryQA"));
        QCOMPARE(proj2.projectPath(), savedPath);
        QVERIFY(stack2.isDirty());
        bool foundClip = false;
        for (const auto& t : tl2.rawTracks()) {
            for (const auto& c : t.clips) {
                if (c.name == QStringLiteral("OriginalClip")) foundClip = true;
            }
        }
        QVERIFY(foundClip);

        // Save clears recovery entry and writes .bak backup
        QVERIFY(proj2.saveProject());
        QVERIFY(QFile::exists(savedPath + QStringLiteral(".bak")));
        QVERIFY(!stack2.isDirty());
        QVERIFY(proj2.recoveryEntriesVariant().isEmpty());

        // Autosave + discardRecovery cleanup
        QVERIFY(proj2.saveAutosave());
        QCOMPARE(proj2.recoveryEntriesVariant().size(), 1);
        proj2.discardRecovery(recId);
        QVERIFY(proj2.recoveryEntriesVariant().isEmpty());

        // Missing media relink updates both ProjectModel and TimelineModel clip sourcePath
        const QString sampleImg = QStringLiteral(ORSTUDIO_SOURCE_DIR) + QStringLiteral("/sample-media/images-1.jpg");
        if (QFile::exists(sampleImg)) {
            const QString mid = QStringLiteral("m_missing_1");
            proj2.addMediaItem({
                {QStringLiteral("id"), mid},
                {QStringLiteral("name"), QStringLiteral("missing.jpg")},
                {QStringLiteral("filePath"), dir.filePath(QStringLiteral("gone.jpg"))},
                {QStringLiteral("mediaType"), QStringLiteral("image")},
                {QStringLiteral("missing"), true}
            });
            const QString imgTrk = tl2.firstTrackIdByKind(QStringLiteral("image"));
            tl2.addClip(imgTrk, {
                {QStringLiteral("mediaId"), mid},
                {QStringLiteral("name"), QStringLiteral("missing.jpg")},
                {QStringLiteral("kind"), QStringLiteral("image")},
                {QStringLiteral("sourcePath"), dir.filePath(QStringLiteral("gone.jpg"))},
                {QStringLiteral("startTicks"), 0LL},
                {QStringLiteral("durationTicks"), 120000LL}
            });
            QVERIFY(mm2.relinkMedia(mid, sampleImg));
            const QVariantMap relinked = proj2.findMediaItem(mid);
            QCOMPARE(relinked.value(QStringLiteral("missing")).toBool(), false);
            QCOMPARE(relinked.value(QStringLiteral("filePath")).toString(), QDir::fromNativeSeparators(QFileInfo(sampleImg).absoluteFilePath()));
            bool clipUpdated = false;
            for (const auto& t : tl2.rawTracks()) {
                for (const auto& c : t.clips) {
                    if (c.mediaId == mid && c.sourcePath == relinked.value(QStringLiteral("filePath")).toString()) {
                        clipUpdated = true;
                    }
                }
            }
            QVERIFY(clipUpdated);
        }

        // Clean close resets state safely
        proj2.closeProject();
        QVERIFY(!proj2.hasProject());
        db.close();
    }
};

QTEST_MAIN(FoundationTests)
#include "FoundationTests.moc"

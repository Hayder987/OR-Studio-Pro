#include "agent/AgentTerminalManager.h"
#include "agent/AppControlApi.h"
#include "ai/AiAnalyzer.h"
#include "audio/AudioEngine.h"
#include "color/ColorEngine.h"
#include "core/AppInfo.h"
#include "core/CommandStack.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/Settings.h"
#include "effects/EffectRegistry.h"
#include "export/ExportEngine.h"
#include "media/MediaManager.h"
#include "motion/SubtitleCodec.h"
#include "playback/PlaybackController.h"
#include "project/ProjectModel.h"
#include "render/D3D11Backend.h"
#include "storage/StorageDb.h"
#include "timeline/TimelineModel.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <cstdio>

int main(int argc, char* argv[]) {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QLatin1String(orstudio::AppInfo::kName));
    app.setApplicationVersion(QLatin1String(orstudio::AppInfo::kVersion));
    app.setOrganizationName(QLatin1String(orstudio::AppInfo::kOrgName));
    app.setOrganizationDomain(QLatin1String(orstudio::AppInfo::kOrgDomain));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/or_studio_pro.svg")));

    orstudio::Logger::initialize();
    orstudio::Logger::info(QStringLiteral("app"),
                           QStringLiteral("Starting %1 v%2 (%3)")
                               .arg(QLatin1String(orstudio::AppInfo::kName),
                                    QLatin1String(orstudio::AppInfo::kVersion),
                                    QLatin1String(orstudio::AppInfo::kPackageId)));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("OR Studio Pro"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption smokeOpt(QStringLiteral("smoke-test"),
                                      QStringLiteral("Initialize subsystems, load UI, output diagnostics, and exit."));
    const QCommandLineOption shotOpt(QStringLiteral("screenshot"),
                                     QStringLiteral("Capture rendered main window PNG to path and exit."),
                                     QStringLiteral("path"));
    const QCommandLineOption editorDemoOpt(QStringLiteral("open-sample-preview"),
                                           QStringLiteral("Open editor preloaded with read-only sample-media references for QA."));
    const QCommandLineOption importSampleOpt(QStringLiteral("import-sample-media"),
                                             QStringLiteral("Import real sample-media via MediaManager and generate thumbnails/filmstrips/waveforms for QA."));
    parser.addOption(smokeOpt);
    parser.addOption(shotOpt);
    parser.addOption(editorDemoOpt);
    parser.addOption(importSampleOpt);
    parser.addPositionalArgument(QStringLiteral("project"),
                                 QStringLiteral("Optional .orsp project file to open on launch."));
    parser.process(app);

    orstudio::Settings settings;
    orstudio::HardwareInfo hwInfo;
    hwInfo.probe();
    orstudio::Logger::info(QStringLiteral("hw"), hwInfo.summaryText());

    orstudio::D3D11Backend renderBackend;
    renderBackend.initialize(settings.preferredGpuIndex(), !settings.hardwareAcceleration());
    const bool gpuSelfTestOk = renderBackend.runColorAdjustSelfTest();

    orstudio::StorageDb storageDb;
    storageDb.open();

    orstudio::CommandStack commandStack;
    orstudio::TimelineModel timelineModel(&commandStack);
    orstudio::ProjectModel projectModel(&commandStack, &timelineModel, &storageDb);
    orstudio::MediaManager mediaManager(&projectModel, &timelineModel, &storageDb,
                                        hwInfo.ffmpegPath(), hwInfo.ffprobePath());
    orstudio::EffectRegistry effectRegistry;
    orstudio::ColorEngine colorEngine;
    orstudio::SubtitleCodec subtitleCodec;
    orstudio::PlaybackController playbackController(&timelineModel, &projectModel, &mediaManager,
                                                    &renderBackend, hwInfo.ffmpegPath());
    orstudio::AudioEngine audioEngine(&timelineModel, &mediaManager, &playbackController);
    orstudio::AiAnalyzer aiAnalyzer(&timelineModel, hwInfo.ffmpegPath());
    orstudio::AppControlApi appControlApi(&commandStack, &projectModel, &timelineModel,
                                          &mediaManager, &playbackController, &effectRegistry, &aiAnalyzer);
    orstudio::AgentTerminalManager agentTerminal;
    agentTerminal.attachControlApi(&appControlApi);
    orstudio::ExportEngine exportEngine(&timelineModel, &projectModel, hwInfo.ffmpegPath(), hwInfo.ffprobePath());
    projectModel.setAutosaveIntervalSec(settings.autosaveIntervalSec());
    QObject::connect(&settings, &orstudio::Settings::autosaveIntervalSecChanged, &projectModel,
                     [&settings, &projectModel]() { projectModel.setAutosaveIntervalSec(settings.autosaveIntervalSec()); });
    QObject::connect(&projectModel, &orstudio::ProjectModel::projectChanged, &settings,
                     [&settings, &projectModel, &agentTerminal]() {
                         if (projectModel.hasProject() && !projectModel.projectPath().isEmpty()) {
                             const QString projDir = QFileInfo(projectModel.projectPath()).absolutePath();
                             settings.setLastProjectPath(projectModel.projectPath());
                             settings.setLastProjectDir(projDir);
                             agentTerminal.setWorkingDirectory(projDir);
                             settings.sync();
                         }
                     });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &projectModel,
                     [&projectModel, &settings]() {
                         projectModel.preserveRecoveryOnExit();
                         settings.sync();
                     });

    if (parser.isSet(importSampleOpt)) {
        const QString sampleDir = QDir::current().filePath(QStringLiteral("sample-media"));
        projectModel.createProject({
            {QStringLiteral("name"), QStringLiteral("OR_SAMPLE_MEDIA_QA")},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080},
            {QStringLiteral("fpsNum"), 30},
            {QStringLiteral("fpsDen"), 1}
        });
        mediaManager.importFiles({
            sampleDir + QStringLiteral("/video-1.mp4"),
            sampleDir + QStringLiteral("/video-2.mp4"),
            sampleDir + QStringLiteral("/images-1.jpg"),
            sampleDir + QStringLiteral("/images-3.avif"),
            sampleDir + QStringLiteral("/zzzz9999333.mp3"),
            sampleDir + QStringLiteral("/sample-captions.srt")
        });
        mediaManager.waitForIdle(30000);
        auto& tracks = timelineModel.rawTracks();
        if (tracks.size() >= 5) {
            timelineModel.addClip(tracks[0].id, {
                {QStringLiteral("name"), QStringLiteral("Opening Title Sequence")},
                {QStringLiteral("kind"), QStringLiteral("text")},
                {QStringLiteral("textContent"), QStringLiteral("Opening Title Sequence")},
                {QStringLiteral("startTicks"), 0LL},
                {QStringLiteral("durationTicks"), 204000LL}
            });
            timelineModel.addClip(tracks[0].id, {
                {QStringLiteral("name"), QStringLiteral("Lower Third — Scene 01")},
                {QStringLiteral("kind"), QStringLiteral("text")},
                {QStringLiteral("textContent"), QStringLiteral("Lower Third — Scene 01")},
                {QStringLiteral("startTicks"), 228000LL},
                {QStringLiteral("durationTicks"), 252000LL}
            });
            const auto img1 = projectModel.findMediaByPath(sampleDir + QStringLiteral("/images-1.jpg"));
            if (!img1.isEmpty()) {
                mediaManager.addMediaToTimeline(img1.value(QStringLiteral("id")).toString(), 0LL, tracks[1].id);
            }
            const auto v1 = projectModel.findMediaByPath(sampleDir + QStringLiteral("/video-1.mp4"));
            if (!v1.isEmpty()) {
                mediaManager.addMediaToTimeline(v1.value(QStringLiteral("id")).toString(), 0LL, tracks[3].id);
                if (!tracks[3].clips.isEmpty()) {
                    timelineModel.trimClipRight(tracks[3].clips.last().id, 408000LL);
                }
            }
            const auto v2 = projectModel.findMediaByPath(sampleDir + QStringLiteral("/video-2.mp4"));
            if (!v2.isEmpty()) {
                mediaManager.addMediaToTimeline(v2.value(QStringLiteral("id")).toString(), 408000LL, tracks[3].id);
                if (!tracks[3].clips.isEmpty()) {
                    timelineModel.trimClipRight(tracks[3].clips.last().id, 312000LL);
                }
            }
            if (!tracks[3].clips.isEmpty()) {
                timelineModel.setSelectedClipId(tracks[3].clips.first().id);
                timelineModel.addDissolveAtSelectedCut();
            }
            const auto a1 = projectModel.findMediaByPath(sampleDir + QStringLiteral("/zzzz9999333.mp3"));
            if (!a1.isEmpty()) {
                mediaManager.addMediaToTimeline(a1.value(QStringLiteral("id")).toString(), 0LL, tracks[4].id);
                if (!tracks[4].clips.isEmpty()) {
                    timelineModel.updateClipProperty(tracks[4].clips.last().id, QStringLiteral("fadeInSec"), 0.8);
                    timelineModel.updateClipProperty(tracks[4].clips.last().id, QStringLiteral("fadeOutSec"), 0.5);
                }
            }
            timelineModel.setPlayheadTicks(120000LL);
            playbackController.refreshLayers();
            playbackController.waitForPreviewFrame(8000);
            commandStack.markClean();
        }
    } else if (parser.isSet(editorDemoOpt)) {
        const QString sampleDir = QDir::current().filePath(QStringLiteral("sample-media"));
        projectModel.loadSamplePreviewLayout(sampleDir);
    } else if (!parser.positionalArguments().isEmpty()) {
        const QString candidate = orstudio::ProjectModel::normalizeLocalPath(parser.positionalArguments().first());
        if (candidate.endsWith(QStringLiteral(".orsp"), Qt::CaseInsensitive) && QFileInfo::exists(candidate)) {
            if (projectModel.openProject(candidate)) {
                playbackController.refreshLayers();
                orstudio::Logger::info(QStringLiteral("app"),
                                       QStringLiteral("Opened project from CLI argument: %1").arg(candidate));
            } else {
                orstudio::Logger::warn(QStringLiteral("app"),
                                       QStringLiteral("Failed to open CLI project '%1': %2")
                                           .arg(candidate, projectModel.lastError()));
            }
        }
    } else if (!parser.isSet(smokeOpt) && !parser.isSet(shotOpt) && settings.restoreLastProject()) {
        const QString lastPath = settings.lastProjectPath();
        if (!lastPath.isEmpty() && QFileInfo::exists(lastPath)) {
            if (projectModel.openProject(lastPath)) {
                playbackController.refreshLayers();
                orstudio::Logger::info(QStringLiteral("app"),
                                       QStringLiteral("Restored last working project: %1").arg(lastPath));
            }
        }
    }

    QQmlApplicationEngine engine;
    QVariantMap appMeta;
    appMeta.insert(QStringLiteral("name"), QLatin1String(orstudio::AppInfo::kName));
    appMeta.insert(QStringLiteral("tagline"), QLatin1String(orstudio::AppInfo::kTagline));
    appMeta.insert(QStringLiteral("version"), QLatin1String(orstudio::AppInfo::kVersion));
    appMeta.insert(QStringLiteral("packageId"), QLatin1String(orstudio::AppInfo::kPackageId));
    appMeta.insert(QStringLiteral("copyright"), QLatin1String(orstudio::AppInfo::kCopyright));
    appMeta.insert(QStringLiteral("logPath"), orstudio::Logger::logFilePath());

    QVariantMap renderCaps = renderBackend.capabilities().toVariantMap();
    renderCaps.insert(QStringLiteral("computeSelfTestPassed"), gpuSelfTestOk);

    engine.rootContext()->setContextProperty(QStringLiteral("appMeta"), appMeta);
    engine.rootContext()->setContextProperty(QStringLiteral("hwInfo"), &hwInfo);
    engine.rootContext()->setContextProperty(QStringLiteral("renderCaps"), renderCaps);
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("commandStack"), &commandStack);
    engine.rootContext()->setContextProperty(QStringLiteral("timelineModel"), &timelineModel);
    engine.rootContext()->setContextProperty(QStringLiteral("projectModel"), &projectModel);
    engine.rootContext()->setContextProperty(QStringLiteral("mediaManager"), &mediaManager);
    engine.rootContext()->setContextProperty(QStringLiteral("effectRegistry"), &effectRegistry);
    engine.rootContext()->setContextProperty(QStringLiteral("colorEngine"), &colorEngine);
    engine.rootContext()->setContextProperty(QStringLiteral("subtitleCodec"), &subtitleCodec);
    engine.rootContext()->setContextProperty(QStringLiteral("playbackController"), &playbackController);
    engine.rootContext()->setContextProperty(QStringLiteral("audioEngine"), &audioEngine);
    engine.rootContext()->setContextProperty(QStringLiteral("aiAnalyzer"), &aiAnalyzer);
    engine.rootContext()->setContextProperty(QStringLiteral("appControlApi"), &appControlApi);
    engine.rootContext()->setContextProperty(QStringLiteral("agentTerminal"), &agentTerminal);
    engine.rootContext()->setContextProperty(QStringLiteral("exportEngine"), &exportEngine);

    const QUrl url(QStringLiteral("qrc:/ui/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreated,
        &app,
        [url](QObject* obj, const QUrl& objUrl) {
            if (!obj && url == objUrl) {
                orstudio::Logger::error(QStringLiteral("qml"), QStringLiteral("Failed to load root QML"));
                QCoreApplication::exit(1);
            }
        },
        Qt::QueuedConnection
    );
    engine.load(url);

    if (parser.isSet(smokeOpt) || parser.isSet(shotOpt)) {
        const QString shotPath = parser.value(shotOpt);
        const bool isSmoke = parser.isSet(smokeOpt);
        QTimer::singleShot(900, &app, [&engine, &hwInfo, renderCaps, shotPath, isSmoke]() {
            if (!shotPath.isEmpty() && !engine.rootObjects().isEmpty()) {
                if (auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
                    const QImage img = win->grabWindow();
                    const bool saved = img.save(shotPath, "PNG");
                    orstudio::Logger::info(QStringLiteral("app"),
                                           QStringLiteral("Screenshot %1 -> %2 (%3x%4)")
                                               .arg(saved ? QStringLiteral("saved") : QStringLiteral("FAILED"),
                                                    shotPath)
                                               .arg(img.width()).arg(img.height()));
                }
            }
            if (isSmoke) {
                QJsonObject report;
                report.insert(QStringLiteral("app"), QLatin1String(orstudio::AppInfo::kName));
                report.insert(QStringLiteral("version"), QLatin1String(orstudio::AppInfo::kVersion));
                report.insert(QStringLiteral("hardware"), QJsonObject::fromVariantMap(hwInfo.toVariantMap()));
                report.insert(QStringLiteral("render"), QJsonObject::fromVariantMap(renderCaps));
                const QByteArray json = QJsonDocument(report).toJson(QJsonDocument::Indented);
                std::fwrite(json.constData(), 1, static_cast<size_t>(json.size()), stdout);
                std::fflush(stdout);
            }
            QCoreApplication::exit(0);
        });
    }

    const int rc = app.exec();
    storageDb.close();
    renderBackend.shutdown();
    orstudio::Logger::info(QStringLiteral("app"), QStringLiteral("Exited with code %1").arg(rc));
    orstudio::Logger::shutdown();
    return rc;
}

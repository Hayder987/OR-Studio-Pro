#include "core/AppInfo.h"
#include "core/CommandStack.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/Settings.h"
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
    parser.addOption(smokeOpt);
    parser.addOption(shotOpt);
    parser.addOption(editorDemoOpt);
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
    projectModel.setAutosaveIntervalSec(settings.autosaveIntervalSec());
    QObject::connect(&settings, &orstudio::Settings::autosaveIntervalSecChanged, &projectModel,
                     [&settings, &projectModel]() { projectModel.setAutosaveIntervalSec(settings.autosaveIntervalSec()); });

    if (parser.isSet(editorDemoOpt)) {
        const QString sampleDir = QDir::current().filePath(QStringLiteral("sample-media"));
        projectModel.loadSamplePreviewLayout(sampleDir);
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

#include "core/AppInfo.h"
#include "core/HardwareInfo.h"
#include "core/Logger.h"
#include "core/Settings.h"
#include "render/D3D11Backend.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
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
    // Prefer Direct3D 11 for Qt Quick rendering to match native D3D11 compute pipeline.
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
    parser.addOption(smokeOpt);
    parser.addOption(shotOpt);
    parser.process(app);

    orstudio::Settings settings;
    orstudio::HardwareInfo hwInfo;
    hwInfo.probe();
    orstudio::Logger::info(QStringLiteral("hw"), hwInfo.summaryText());

    orstudio::D3D11Backend renderBackend;
    const bool forceSw = !settings.hardwareAcceleration();
    renderBackend.initialize(settings.preferredGpuIndex(), forceSw);
    const bool gpuSelfTestOk = renderBackend.runColorAdjustSelfTest();
    orstudio::Logger::info(QStringLiteral("render.selftest"),
                           gpuSelfTestOk ? QStringLiteral("D3D11 compute shader test PASS")
                                         : QStringLiteral("D3D11 compute shader test SKIP/FAIL"));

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
        QTimer::singleShot(800, &app, [&engine, &hwInfo, renderCaps, shotPath, isSmoke]() {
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
    renderBackend.shutdown();
    orstudio::Logger::info(QStringLiteral("app"), QStringLiteral("Exited with code %1").arg(rc));
    orstudio::Logger::shutdown();
    return rc;
}

#include "core/HardwareInfo.h"

#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi.h>
#endif

namespace orstudio {
namespace {

QString probeToolPath(const QString& name) {
    return QStandardPaths::findExecutable(name);
}

QString probeFfmpegVersion(const QString& ffmpegExe) {
    if (ffmpegExe.isEmpty()) {
        return {};
    }
    QProcess proc;
    proc.start(ffmpegExe, {QStringLiteral("-version")});
    if (!proc.waitForFinished(3000)) {
        proc.kill();
        return {};
    }
    const QString firstLine = QString::fromUtf8(proc.readAllStandardOutput()).section(QLatin1Char('\n'), 0, 0).trimmed();
    return firstLine;
}

#ifdef Q_OS_WIN
QString readCpuBrandString() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                      0, KEY_READ, &key) != ERROR_SUCCESS) {
        return {};
    }
    wchar_t buf[256] = {};
    DWORD size = sizeof(buf);
    DWORD type = 0;
    const LONG rc = RegQueryValueExW(key, L"ProcessorNameString", nullptr, &type,
                                     reinterpret_cast<LPBYTE>(buf), &size);
    RegCloseKey(key);
    if (rc == ERROR_SUCCESS && type == REG_SZ) {
        return QString::fromWCharArray(buf).trimmed();
    }
    return {};
}
#endif

} // namespace

HardwareInfo::HardwareInfo(QObject* parent) : QObject(parent) {}

void HardwareInfo::probe() {
    m_osName = QSysInfo::prettyProductName() + QStringLiteral(" (") + QSysInfo::currentCpuArchitecture() + QStringLiteral(")");
    m_logicalCores = std::max(1, QThread::idealThreadCount());

#ifdef Q_OS_WIN
    m_cpuName = readCpuBrandString();
    if (m_cpuName.isEmpty()) {
        m_cpuName = QStringLiteral("x86_64 Processor");
    }

    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        m_totalRamMB = static_cast<qint64>(mem.ullTotalPhys / (1024ULL * 1024ULL));
        m_availableRamMB = static_cast<qint64>(mem.ullAvailPhys / (1024ULL * 1024ULL));
    }

    m_gpus.clear();
    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory) {
        UINT idx = 0;
        IDXGIAdapter1* adapter = nullptr;
        while (factory->EnumAdapters1(idx, &adapter) != DXGI_ERROR_NOT_FOUND) {
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                GpuInfo g;
                g.index = static_cast<int>(idx);
                g.name = QString::fromWCharArray(desc.Description).trimmed();
                g.vendorId = desc.VendorId;
                g.deviceId = desc.DeviceId;
                g.dedicatedVramMB = static_cast<qint64>(desc.DedicatedVideoMemory / (1024ULL * 1024ULL));
                g.sharedSysMemMB = static_cast<qint64>(desc.SharedSystemMemory / (1024ULL * 1024ULL));
                g.isSoftware = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
                m_gpus.append(g);
            }
            adapter->Release();
            ++idx;
        }
        factory->Release();
    }
#else
    m_cpuName = QSysInfo::currentCpuArchitecture();
#endif

    m_ffmpegPath = probeToolPath(QStringLiteral("ffmpeg"));
    m_ffprobePath = probeToolPath(QStringLiteral("ffprobe"));
    m_ffmpegVersion = probeFfmpegVersion(m_ffmpegPath);

    m_detectedAiClis.clear();
    const QStringList candidates = {
        QStringLiteral("opencode"),
        QStringLiteral("claude"),
        QStringLiteral("gemini"),
        QStringLiteral("codex"),
        QStringLiteral("agy")
    };
    for (const QString& cli : candidates) {
        if (!probeToolPath(cli).isEmpty()) {
            m_detectedAiClis.append(cli);
        }
    }
}

void HardwareInfo::refreshMemory() {
#ifdef Q_OS_WIN
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        m_availableRamMB = static_cast<qint64>(mem.ullAvailPhys / (1024ULL * 1024ULL));
        emit memoryUpdated();
    }
#endif
}

QVariantList HardwareInfo::gpusVariant() const {
    QVariantList out;
    for (const auto& g : m_gpus) {
        QVariantMap m;
        m.insert(QStringLiteral("index"), g.index);
        m.insert(QStringLiteral("name"), g.name);
        m.insert(QStringLiteral("vendorId"), QStringLiteral("0x%1").arg(g.vendorId, 4, 16, QLatin1Char('0')));
        m.insert(QStringLiteral("deviceId"), QStringLiteral("0x%1").arg(g.deviceId, 4, 16, QLatin1Char('0')));
        m.insert(QStringLiteral("dedicatedVramMB"), g.dedicatedVramMB);
        m.insert(QStringLiteral("sharedSysMemMB"), g.sharedSysMemMB);
        m.insert(QStringLiteral("isSoftware"), g.isSoftware);
        out.append(m);
    }
    return out;
}

QString HardwareInfo::summaryText() const {
    QString primaryGpu = QStringLiteral("None");
    for (const auto& g : m_gpus) {
        if (!g.isSoftware) {
            primaryGpu = QStringLiteral("%1 (%2 MB)").arg(g.name).arg(g.dedicatedVramMB);
            break;
        }
    }
    return QStringLiteral("%1 | %2 threads | %3 GB RAM | GPU: %4")
        .arg(m_cpuName)
        .arg(m_logicalCores)
        .arg(QString::number(static_cast<double>(m_totalRamMB) / 1024.0, 'f', 1))
        .arg(primaryGpu);
}

QVariantMap HardwareInfo::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("os"), m_osName);
    m.insert(QStringLiteral("cpu"), m_cpuName);
    m.insert(QStringLiteral("logicalCores"), m_logicalCores);
    m.insert(QStringLiteral("totalRamMB"), m_totalRamMB);
    m.insert(QStringLiteral("availableRamMB"), m_availableRamMB);
    m.insert(QStringLiteral("gpus"), gpusVariant());
    m.insert(QStringLiteral("ffmpegPath"), m_ffmpegPath);
    m.insert(QStringLiteral("ffprobePath"), m_ffprobePath);
    m.insert(QStringLiteral("ffmpegVersion"), m_ffmpegVersion);
    m.insert(QStringLiteral("aiClis"), m_detectedAiClis);
    return m;
}

} // namespace orstudio

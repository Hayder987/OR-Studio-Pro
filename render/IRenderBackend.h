#pragma once

#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace orstudio {

enum class RenderBackendType {
    None,
    D3D11Hardware,
    D3D11WarpSoftware,
    D3D12Future
};

struct RenderCapabilities {
    RenderBackendType backendType = RenderBackendType::None;
    QString backendName;
    QString adapterName;
    QString featureLevel;
    qint64 dedicatedVramMB = 0;
    bool supportsComputeShaders = false;
    bool supportsHlslCompile = false;
    bool isSoftwareFallback = false;
    QString statusMessage;

    QVariantMap toVariantMap() const {
        QVariantMap m;
        m.insert(QStringLiteral("backendName"), backendName);
        m.insert(QStringLiteral("adapterName"), adapterName);
        m.insert(QStringLiteral("featureLevel"), featureLevel);
        m.insert(QStringLiteral("dedicatedVramMB"), dedicatedVramMB);
        m.insert(QStringLiteral("supportsComputeShaders"), supportsComputeShaders);
        m.insert(QStringLiteral("supportsHlslCompile"), supportsHlslCompile);
        m.insert(QStringLiteral("isSoftwareFallback"), isSoftwareFallback);
        m.insert(QStringLiteral("statusMessage"), statusMessage);
        return m;
    }
};

struct ShaderCompileResult {
    bool ok = false;
    QByteArray bytecode;
    QString errorMessage;
};

class IRenderBackend {
public:
    virtual ~IRenderBackend() = default;

    virtual bool initialize(int preferredAdapterIndex = -1, bool forceSoftware = false) = 0;
    virtual void shutdown() = 0;
    virtual bool isInitialized() const = 0;
    virtual RenderCapabilities capabilities() const = 0;

    virtual ShaderCompileResult compileHlsl(const QByteArray& source,
                                            const char* entryPoint,
                                            const char* targetProfile) = 0;
};

} // namespace orstudio

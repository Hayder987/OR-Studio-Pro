#pragma once

#include "render/ComPtr.h"
#include "render/IRenderBackend.h"

#include <QAtomicInt>
#include <QImage>
#include <QMutex>

#ifdef Q_OS_WIN
#include <d3d11.h>
#include <dxgi.h>
#endif

namespace orstudio {

class D3D11Backend final : public IRenderBackend {
public:
    D3D11Backend() = default;
    ~D3D11Backend() override;

    bool initialize(int preferredAdapterIndex = -1, bool forceSoftware = false) override;
    void shutdown() override;
    bool isInitialized() const override { return m_initialized; }
    RenderCapabilities capabilities() const override { return m_caps; }

    ShaderCompileResult compileHlsl(const QByteArray& source,
                                    const char* entryPoint,
                                    const char* targetProfile) override;

    bool runColorAdjustSelfTest();

    struct ColorAdjustParams {
        float exposure = 0.0f;
        float contrast = 1.0f;
        float highlights = 0.0f;
        float shadows = 0.0f;
        float saturation = 1.0f;
        float temperature = 0.0f;
        float opacity = 1.0f;
    };

    // Applies color grading + opacity using HLSL SM 5.0 SRV->UAV compute shader (GT 730 FL 11_0 safe),
    // automatically falling back to CPU when compute shaders are unavailable.
    QImage applyColorAdjust(const QImage& input, const ColorAdjustParams& params,
                            bool forceCpu = false, bool* outUsedGpu = nullptr);
    static QImage applyColorAdjustCpu(const QImage& input, const ColorAdjustParams& params);
    bool lastPassUsedGpu() const { return m_lastPassUsedGpu.loadAcquire() != 0; }

#ifdef Q_OS_WIN
    ID3D11Device* device() const { return m_device.get(); }
    ID3D11DeviceContext* context() const { return m_context.get(); }
#endif

private:
    bool m_initialized = false;
    QAtomicInt m_lastPassUsedGpu{0};
    mutable QMutex m_contextMutex;
    RenderCapabilities m_caps;
#ifdef Q_OS_WIN
    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11ComputeShader> m_gradeShader;
    bool m_gradeShaderAttempted = false;
#endif
};

} // namespace orstudio

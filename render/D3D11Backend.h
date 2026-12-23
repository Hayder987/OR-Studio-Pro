#pragma once

#include "render/ComPtr.h"
#include "render/IRenderBackend.h"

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

#ifdef Q_OS_WIN
    ID3D11Device* device() const { return m_device.get(); }
    ID3D11DeviceContext* context() const { return m_context.get(); }
#endif

private:
    bool m_initialized = false;
    RenderCapabilities m_caps;
#ifdef Q_OS_WIN
    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
#endif
};

} // namespace orstudio

#include "render/D3D11Backend.h"
#include "core/Logger.h"

#include <QMutexLocker>
#include <algorithm>
#include <cmath>
#include <cstring>

#ifdef Q_OS_WIN
#include <d3dcompiler.h>
#include <vector>
#endif

namespace orstudio {
namespace {

#ifdef Q_OS_WIN
QString featureLevelToString(D3D_FEATURE_LEVEL fl) {
    switch (fl) {
        case D3D_FEATURE_LEVEL_11_1: return QStringLiteral("11_1");
        case D3D_FEATURE_LEVEL_11_0: return QStringLiteral("11_0");
        case D3D_FEATURE_LEVEL_10_1: return QStringLiteral("10_1");
        case D3D_FEATURE_LEVEL_10_0: return QStringLiteral("10_0");
        case D3D_FEATURE_LEVEL_9_3:  return QStringLiteral("9_3");
        case D3D_FEATURE_LEVEL_9_2:  return QStringLiteral("9_2");
        case D3D_FEATURE_LEVEL_9_1:  return QStringLiteral("9_1");
        default: return QStringLiteral("unknown");
    }
}

bool isHardwareUsableAdapter(const DXGI_ADAPTER_DESC1& desc) {
    return (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0;
}
#endif

#ifdef Q_OS_WIN
constexpr const char* kFullColorGradeCsHlsl = R"(
cbuffer GradeParams : register(b0) {
    float exposure;
    float contrast;
    float highlights;
    float shadows;
    float saturation;
    float temperature;
    float opacity;
    float pad0;
};

Texture2D<float4> InputTex : register(t0);
RWTexture2D<float4> OutputTex : register(u0);

[numthreads(8, 8, 1)]
void CSMain(uint3 dtid : SV_DispatchThreadID) {
    uint w, h;
    OutputTex.GetDimensions(w, h);
    if (dtid.x >= w || dtid.y >= h) return;

    float4 px = InputTex.Load(int3(dtid.xy, 0));
    float3 c = px.rgb * exp2(exposure);
    c = (c - 0.5f) * contrast + 0.5f;
    float luma = dot(c, float3(0.2126f, 0.7152f, 0.0722f));
    float shMask = saturate(1.0f - luma * 2.0f);
    float hiMask = saturate((luma - 0.5f) * 2.0f);
    c += shMask * shadows * 0.25f;
    c += hiMask * highlights * 0.25f;
    c.r += temperature * 0.12f;
    c.b -= temperature * 0.12f;
    luma = dot(c, float3(0.2126f, 0.7152f, 0.0722f));
    c = lerp(float3(luma, luma, luma), c, saturation);
    OutputTex[dtid.xy] = float4(saturate(c), saturate(px.a * opacity));
}
)";
#endif

constexpr const char* kColorAdjustCsHlsl = R"(
cbuffer AdjustParams : register(b0) {
    float exposure;
    float contrast;
    float saturation;
    float pad;
};
Texture2D<float4> InTex : register(t0);
RWTexture2D<float4> OutTex : register(u0);
[numthreads(8, 8, 1)]
void CSMain(uint3 dtid : SV_DispatchThreadID) {
    float4 c = InTex.Load(int3(dtid.xy, 0));
    c.rgb *= exp2(exposure);
    c.rgb = (c.rgb - 0.5) * contrast + 0.5;
    float luma = dot(c.rgb, float3(0.2126, 0.7152, 0.0722));
    c.rgb = lerp(luma.xxx, c.rgb, saturation);
    OutTex[dtid.xy] = saturate(c);
}
)";

} // namespace

D3D11Backend::~D3D11Backend() {
    shutdown();
}

bool D3D11Backend::initialize(int preferredAdapterIndex, bool forceSoftware) {
    shutdown();
    m_caps = RenderCapabilities{};

#ifndef Q_OS_WIN
    m_caps.backendType = RenderBackendType::None;
    m_caps.backendName = QStringLiteral("Unavailable");
    m_caps.statusMessage = QStringLiteral("Direct3D 11 is Windows-only");
    return false;
#else
    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL actualLevel = D3D_FEATURE_LEVEL_10_0;
    HRESULT hr = E_FAIL;

    ComPtr<IDXGIAdapter1> chosenAdapter;
    DXGI_ADAPTER_DESC1 chosenDesc{};

    if (!forceSoftware) {
        ComPtr<IDXGIFactory1> factory;
        if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.put())))) {
            std::vector<ComPtr<IDXGIAdapter1>> adapters;
            UINT idx = 0;
            IDXGIAdapter1* raw = nullptr;
            while (factory->EnumAdapters1(idx, &raw) != DXGI_ERROR_NOT_FOUND) {
                adapters.emplace_back(raw);
                ++idx;
            }

            // Pick preferred index if valid and hardware, else pick highest dedicated VRAM hardware adapter.
            qint64 bestScore = -1;
            for (size_t i = 0; i < adapters.size(); ++i) {
                DXGI_ADAPTER_DESC1 desc{};
                if (FAILED(adapters[i]->GetDesc1(&desc)) || !isHardwareUsableAdapter(desc)) {
                    continue;
                }
                const bool isPreferred = (preferredAdapterIndex >= 0 && static_cast<int>(i) == preferredAdapterIndex);
                const qint64 score = isPreferred ? (1LL << 60) : static_cast<qint64>(desc.DedicatedVideoMemory);
                if (score > bestScore) {
                    bestScore = score;
                    chosenAdapter = adapters[i];
                    chosenDesc = desc;
                }
            }
        }

        if (chosenAdapter) {
            hr = D3D11CreateDevice(
                chosenAdapter.get(),
                D3D_DRIVER_TYPE_UNKNOWN,
                nullptr,
                flags,
                levels,
                static_cast<UINT>(std::size(levels)),
                D3D11_SDK_VERSION,
                m_device.put(),
                &actualLevel,
                m_context.put()
            );
            if (FAILED(hr)) {
                // Retry without 11_1 for older drivers (e.g., Fermi/GT 730).
                hr = D3D11CreateDevice(
                    chosenAdapter.get(),
                    D3D_DRIVER_TYPE_UNKNOWN,
                    nullptr,
                    flags,
                    levels + 1,
                    static_cast<UINT>(std::size(levels) - 1),
                    D3D11_SDK_VERSION,
                    m_device.put(),
                    &actualLevel,
                    m_context.put()
                );
            }
        }
    }

    bool usedWarp = false;
    if (FAILED(hr) || !m_device) {
        Logger::warn(QStringLiteral("render.d3d11"),
                     forceSoftware ? QStringLiteral("Software WARP requested explicitly")
                                   : QStringLiteral("Hardware D3D11 init failed (hr=0x%1), falling back to WARP").arg(static_cast<qulonglong>(hr), 0, 16));
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            flags,
            levels + 1,
            static_cast<UINT>(std::size(levels) - 1),
            D3D11_SDK_VERSION,
            m_device.put(),
            &actualLevel,
            m_context.put()
        );
        usedWarp = SUCCEEDED(hr);
    }

    if (FAILED(hr) || !m_device) {
        m_caps.backendType = RenderBackendType::None;
        m_caps.backendName = QStringLiteral("None");
        m_caps.statusMessage = QStringLiteral("D3D11 initialization failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16);
        Logger::error(QStringLiteral("render.d3d11"), m_caps.statusMessage);
        return false;
    }

    m_caps.backendType = usedWarp ? RenderBackendType::D3D11WarpSoftware : RenderBackendType::D3D11Hardware;
    m_caps.backendName = usedWarp ? QStringLiteral("Direct3D 11 (WARP Software)") : QStringLiteral("Direct3D 11");
    m_caps.adapterName = usedWarp ? QStringLiteral("Microsoft Basic Render Driver (WARP)")
                                  : QString::fromWCharArray(chosenDesc.Description).trimmed();
    m_caps.dedicatedVramMB = usedWarp ? 0 : static_cast<qint64>(chosenDesc.DedicatedVideoMemory / (1024ULL * 1024ULL));
    m_caps.featureLevel = featureLevelToString(actualLevel);
    m_caps.supportsComputeShaders = (actualLevel >= D3D_FEATURE_LEVEL_11_0);
    m_caps.isSoftwareFallback = usedWarp;

    const ShaderCompileResult csCheck = compileHlsl(
        QByteArray(kColorAdjustCsHlsl),
        "CSMain",
        m_caps.supportsComputeShaders ? "cs_5_0" : "cs_4_0"
    );
    m_caps.supportsHlslCompile = csCheck.ok;
    m_caps.statusMessage = csCheck.ok
                               ? QStringLiteral("Ready (%1, FL %2)").arg(m_caps.adapterName, m_caps.featureLevel)
                               : QStringLiteral("D3D11 ready; shader check failed: %1").arg(csCheck.errorMessage);

    m_initialized = true;
    Logger::info(QStringLiteral("render.d3d11"),
                 QStringLiteral("Initialized %1 | Adapter: %2 | VRAM: %3 MB | FL: %4 | HLSL: %5")
                     .arg(m_caps.backendName, m_caps.adapterName)
                     .arg(m_caps.dedicatedVramMB)
                     .arg(m_caps.featureLevel, m_caps.supportsHlslCompile ? QStringLiteral("ok") : QStringLiteral("fail")));
    return true;
#endif
}

void D3D11Backend::shutdown() {
    QMutexLocker locker(&m_contextMutex);
#ifdef Q_OS_WIN
    m_gradeShader.reset();
    m_gradeShaderAttempted = false;
    if (m_context) {
        m_context->ClearState();
    }
    m_context.reset();
    m_device.reset();
#endif
    m_initialized = false;
}

ShaderCompileResult D3D11Backend::compileHlsl(const QByteArray& source,
                                              const char* entryPoint,
                                              const char* targetProfile) {
    ShaderCompileResult result;
#ifdef Q_OS_WIN
    ComPtr<ID3DBlob> code;
    ComPtr<ID3DBlob> errors;
    const HRESULT hr = D3DCompile(
        source.constData(),
        static_cast<SIZE_T>(source.size()),
        "orstudio_inline.hlsl",
        nullptr,
        nullptr,
        entryPoint,
        targetProfile,
        D3DCOMPILE_OPTIMIZATION_LEVEL2,
        0,
        code.put(),
        errors.put()
    );
    if (FAILED(hr) || !code) {
        if (errors) {
            result.errorMessage = QString::fromUtf8(
                static_cast<const char*>(errors->GetBufferPointer()),
                static_cast<int>(errors->GetBufferSize())
            ).trimmed();
        } else {
            result.errorMessage = QStringLiteral("D3DCompile failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16);
        }
        return result;
    }
    result.ok = true;
    result.bytecode = QByteArray(
        static_cast<const char*>(code->GetBufferPointer()),
        static_cast<int>(code->GetBufferSize())
    );
#else
    Q_UNUSED(source);
    Q_UNUSED(entryPoint);
    Q_UNUSED(targetProfile);
    result.errorMessage = QStringLiteral("HLSL compilation is Windows-only");
#endif
    return result;
}

bool D3D11Backend::runColorAdjustSelfTest() {
#ifdef Q_OS_WIN
    if (!m_initialized || !m_device || !m_context || !m_caps.supportsComputeShaders) {
        return false;
    }
    const ShaderCompileResult compiled = compileHlsl(QByteArray(kColorAdjustCsHlsl), "CSMain", "cs_5_0");
    if (!compiled.ok) {
        Logger::warn(QStringLiteral("render.selftest"), compiled.errorMessage);
        return false;
    }
    ComPtr<ID3D11ComputeShader> shader;
    HRESULT hr = m_device->CreateComputeShader(compiled.bytecode.constData(),
                                               static_cast<SIZE_T>(compiled.bytecode.size()),
                                               nullptr, shader.put());
    if (FAILED(hr)) {
        Logger::warn(QStringLiteral("render.selftest"), QStringLiteral("CreateComputeShader failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16));
        return false;
    }

    // Use separate SRV input + UAV output textures so FL 11_0 GPUs (e.g., GT 730)
    // do not require optional typed UAV load support.
    D3D11_TEXTURE2D_DESC inDesc{};
    inDesc.Width = 16;
    inDesc.Height = 16;
    inDesc.MipLevels = 1;
    inDesc.ArraySize = 1;
    inDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    inDesc.SampleDesc.Count = 1;
    inDesc.Usage = D3D11_USAGE_IMMUTABLE;
    inDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    std::vector<float> pixels(16 * 16 * 4, 0.25f);
    for (size_t i = 0; i < 16 * 16; ++i) {
        pixels[i * 4 + 3] = 1.0f;
    }
    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = pixels.data();
    initData.SysMemPitch = 16 * 4 * sizeof(float);

    ComPtr<ID3D11Texture2D> inTex;
    hr = m_device->CreateTexture2D(&inDesc, &initData, inTex.put());
    if (FAILED(hr)) {
        Logger::warn(QStringLiteral("render.selftest"), QStringLiteral("CreateTexture2D(in) failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16));
        return false;
    }
    ComPtr<ID3D11ShaderResourceView> srv;
    hr = m_device->CreateShaderResourceView(inTex.get(), nullptr, srv.put());
    if (FAILED(hr)) {
        Logger::warn(QStringLiteral("render.selftest"), QStringLiteral("CreateSRV failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16));
        return false;
    }

    D3D11_TEXTURE2D_DESC outDesc = inDesc;
    outDesc.Usage = D3D11_USAGE_DEFAULT;
    outDesc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    ComPtr<ID3D11Texture2D> outTex;
    hr = m_device->CreateTexture2D(&outDesc, nullptr, outTex.put());
    if (FAILED(hr)) {
        Logger::warn(QStringLiteral("render.selftest"), QStringLiteral("CreateTexture2D(out) failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16));
        return false;
    }
    ComPtr<ID3D11UnorderedAccessView> uav;
    hr = m_device->CreateUnorderedAccessView(outTex.get(), nullptr, uav.put());
    if (FAILED(hr)) {
        Logger::warn(QStringLiteral("render.selftest"), QStringLiteral("CreateUAV failed: 0x%1").arg(static_cast<qulonglong>(hr), 0, 16));
        return false;
    }

    struct Params { float exposure, contrast, saturation, pad; } params{1.0f, 1.0f, 1.0f, 0.0f};
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(Params);
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA cbData{&params, 0, 0};
    ComPtr<ID3D11Buffer> cb;
    hr = m_device->CreateBuffer(&bd, &cbData, cb.put());
    if (FAILED(hr)) {
        return false;
    }

    ID3D11ShaderResourceView* srvs[] = {srv.get()};
    ID3D11UnorderedAccessView* uavs[] = {uav.get()};
    ID3D11Buffer* cbs[] = {cb.get()};
    m_context->CSSetShader(shader.get(), nullptr, 0);
    m_context->CSSetConstantBuffers(0, 1, cbs);
    m_context->CSSetShaderResources(0, 1, srvs);
    m_context->CSSetUnorderedAccessViews(0, 1, uavs, nullptr);
    m_context->Dispatch(2, 2, 1);

    ID3D11ShaderResourceView* nullSrvs[] = {nullptr};
    ID3D11UnorderedAccessView* nullUavs[] = {nullptr};
    m_context->CSSetShaderResources(0, 1, nullSrvs);
    m_context->CSSetUnorderedAccessViews(0, 1, nullUavs, nullptr);

    D3D11_TEXTURE2D_DESC sd = outDesc;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if (FAILED(m_device->CreateTexture2D(&sd, nullptr, staging.put()))) {
        return false;
    }
    m_context->CopyResource(staging.get(), outTex.get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &mapped))) {
        return false;
    }
    const float* out = static_cast<const float*>(mapped.pData);
    // 0.25 * 2^1.0 = 0.5
    const bool pass = (out[0] > 0.49f && out[0] < 0.51f);
    if (!pass) {
        Logger::warn(QStringLiteral("render.selftest"),
                     QStringLiteral("Unexpected pixel output: r=%1 g=%2 b=%3 a=%4")
                         .arg(out[0]).arg(out[1]).arg(out[2]).arg(out[3]));
    }
    m_context->Unmap(staging.get(), 0);
    return pass;
#else
    return false;
#endif
}

QImage D3D11Backend::applyColorAdjustCpu(const QImage& input, const ColorAdjustParams& params) {
    if (input.isNull()) return {};
    QImage img = input.convertToFormat(QImage::Format_RGBA8888);
    const float expMult = std::pow(2.0f, params.exposure);
    const int w = img.width();
    const int h = img.height();

    for (int y = 0; y < h; ++y) {
        auto* row = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            float r = (row[x * 4 + 0] / 255.0f) * expMult;
            float g = (row[x * 4 + 1] / 255.0f) * expMult;
            float b = (row[x * 4 + 2] / 255.0f) * expMult;
            float a = (row[x * 4 + 3] / 255.0f);

            r = (r - 0.5f) * params.contrast + 0.5f;
            g = (g - 0.5f) * params.contrast + 0.5f;
            b = (b - 0.5f) * params.contrast + 0.5f;

            float luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;
            const float shMask = std::clamp(1.0f - luma * 2.0f, 0.0f, 1.0f);
            const float hiMask = std::clamp((luma - 0.5f) * 2.0f, 0.0f, 1.0f);
            const float deltaTone = shMask * params.shadows * 0.25f + hiMask * params.highlights * 0.25f;
            r += deltaTone + params.temperature * 0.12f;
            g += deltaTone;
            b += deltaTone - params.temperature * 0.12f;

            luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;
            r = luma + (r - luma) * params.saturation;
            g = luma + (g - luma) * params.saturation;
            b = luma + (b - luma) * params.saturation;

            row[x * 4 + 0] = static_cast<uchar>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
            row[x * 4 + 1] = static_cast<uchar>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
            row[x * 4 + 2] = static_cast<uchar>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
            row[x * 4 + 3] = static_cast<uchar>(std::clamp(a * params.opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }
    return img;
}

QImage D3D11Backend::applyColorAdjust(const QImage& input, const ColorAdjustParams& params,
                                      bool forceCpu, bool* outUsedGpu) {
    m_lastPassUsedGpu.storeRelease(0);
    if (outUsedGpu) *outUsedGpu = false;
    if (input.isNull()) return {};

    // Fast identity short-circuit
    if (std::abs(params.exposure) < 1e-4f && std::abs(params.contrast - 1.0f) < 1e-4f &&
        std::abs(params.highlights) < 1e-4f && std::abs(params.shadows) < 1e-4f &&
        std::abs(params.saturation - 1.0f) < 1e-4f && std::abs(params.temperature) < 1e-4f &&
        std::abs(params.opacity - 1.0f) < 1e-4f) {
        return input;
    }

#ifdef Q_OS_WIN
    QMutexLocker locker(&m_contextMutex);
    if (!forceCpu && m_initialized && m_device && m_context && m_caps.supportsComputeShaders) {
        if (!m_gradeShaderAttempted) {
            m_gradeShaderAttempted = true;
            const ShaderCompileResult compiled = compileHlsl(QByteArray(kFullColorGradeCsHlsl), "CSMain", "cs_5_0");
            if (compiled.ok) {
                m_device->CreateComputeShader(compiled.bytecode.constData(),
                                              static_cast<SIZE_T>(compiled.bytecode.size()),
                                              nullptr, m_gradeShader.put());
            } else {
                Logger::warn(QStringLiteral("render.d3d11"), QStringLiteral("Grade shader compile failed: %1").arg(compiled.errorMessage));
            }
        }
        if (m_gradeShader) {
            QImage rgba = input.convertToFormat(QImage::Format_RGBA8888);
            const UINT w = static_cast<UINT>(rgba.width());
            const UINT h = static_cast<UINT>(rgba.height());

            D3D11_TEXTURE2D_DESC inDesc{};
            inDesc.Width = w;
            inDesc.Height = h;
            inDesc.MipLevels = 1;
            inDesc.ArraySize = 1;
            inDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            inDesc.SampleDesc.Count = 1;
            inDesc.Usage = D3D11_USAGE_IMMUTABLE;
            inDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            D3D11_SUBRESOURCE_DATA initData{};
            initData.pSysMem = rgba.constBits();
            initData.SysMemPitch = static_cast<UINT>(rgba.bytesPerLine());

            ComPtr<ID3D11Texture2D> inTex;
            ComPtr<ID3D11ShaderResourceView> srv;
            if (SUCCEEDED(m_device->CreateTexture2D(&inDesc, &initData, inTex.put())) &&
                SUCCEEDED(m_device->CreateShaderResourceView(inTex.get(), nullptr, srv.put()))) {

                D3D11_TEXTURE2D_DESC outDesc = inDesc;
                outDesc.Usage = D3D11_USAGE_DEFAULT;
                outDesc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;

                ComPtr<ID3D11Texture2D> outTex;
                ComPtr<ID3D11UnorderedAccessView> uav;
                if (SUCCEEDED(m_device->CreateTexture2D(&outDesc, nullptr, outTex.put())) &&
                    SUCCEEDED(m_device->CreateUnorderedAccessView(outTex.get(), nullptr, uav.put()))) {

                    struct CBuffer {
                        float exposure, contrast, highlights, shadows;
                        float saturation, temperature, opacity, pad0;
                    } cbVals{params.exposure, params.contrast, params.highlights, params.shadows,
                             params.saturation, params.temperature, params.opacity, 0.0f};

                    D3D11_BUFFER_DESC bd{};
                    bd.ByteWidth = sizeof(CBuffer);
                    bd.Usage = D3D11_USAGE_IMMUTABLE;
                    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                    D3D11_SUBRESOURCE_DATA cbData{&cbVals, 0, 0};
                    ComPtr<ID3D11Buffer> cb;

                    if (SUCCEEDED(m_device->CreateBuffer(&bd, &cbData, cb.put()))) {
                        ID3D11ShaderResourceView* srvs[] = {srv.get()};
                        ID3D11UnorderedAccessView* uavs[] = {uav.get()};
                        ID3D11Buffer* cbs[] = {cb.get()};
                        m_context->CSSetShader(m_gradeShader.get(), nullptr, 0);
                        m_context->CSSetConstantBuffers(0, 1, cbs);
                        m_context->CSSetShaderResources(0, 1, srvs);
                        m_context->CSSetUnorderedAccessViews(0, 1, uavs, nullptr);
                        m_context->Dispatch((w + 7) / 8, (h + 7) / 8, 1);

                        ID3D11ShaderResourceView* nullSrvs[] = {nullptr};
                        ID3D11UnorderedAccessView* nullUavs[] = {nullptr};
                        m_context->CSSetShaderResources(0, 1, nullSrvs);
                        m_context->CSSetUnorderedAccessViews(0, 1, nullUavs, nullptr);

                        D3D11_TEXTURE2D_DESC sd = outDesc;
                        sd.Usage = D3D11_USAGE_STAGING;
                        sd.BindFlags = 0;
                        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                        ComPtr<ID3D11Texture2D> staging;
                        if (SUCCEEDED(m_device->CreateTexture2D(&sd, nullptr, staging.put()))) {
                            m_context->CopyResource(staging.get(), outTex.get());
                            D3D11_MAPPED_SUBRESOURCE mapped{};
                            if (SUCCEEDED(m_context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &mapped))) {
                                QImage outImg(rgba.size(), QImage::Format_RGBA8888);
                                const auto* srcPtr = static_cast<const uchar*>(mapped.pData);
                                for (UINT y = 0; y < h; ++y) {
                                    std::memcpy(outImg.scanLine(static_cast<int>(y)),
                                                srcPtr + static_cast<size_t>(y) * mapped.RowPitch,
                                                static_cast<size_t>(w) * 4);
                                }
                                m_context->Unmap(staging.get(), 0);
                                const bool usedGpu = !m_caps.isSoftwareFallback;
                                m_lastPassUsedGpu.storeRelease(usedGpu ? 1 : 0);
                                if (outUsedGpu) *outUsedGpu = usedGpu;
                                return outImg;
                            }
                        }
                    }
                }
            }
        }
    }
#else
    Q_UNUSED(forceCpu);
#endif
    return applyColorAdjustCpu(input, params);
}

} // namespace orstudio

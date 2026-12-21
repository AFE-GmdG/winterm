// D3D11-Implementierung (siehe d3d11.hpp).
#include "render/d3d11.hpp"

#include "logging/log.hpp"

#include <cstdio>
#include <iterator>
#include <string>

namespace winterm::render {
namespace {

// Hex-Helfer für Logging (LUIDs, HRESULTs).
std::string hex2(unsigned v) {
    char b[16];
    std::snprintf(b, sizeof(b), "%04X", v);
    return b;
}
std::string mb(unsigned long long bytes) {
    return std::to_string(bytes / (1024 * 1024)) + " MB";
}

std::string hr_str(HRESULT hr) {
    return "HRESULT 0x" + ([](HRESULT h) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%08lX", (unsigned long)h);
        return std::string(buf);
    })(hr);
}

const char* feature_level_str(D3D_FEATURE_LEVEL fl) {
    switch (fl) {
    case D3D_FEATURE_LEVEL_11_1: return "11_1";
    case D3D_FEATURE_LEVEL_11_0: return "11_0";
    case D3D_FEATURE_LEVEL_10_1: return "10_1";
    case D3D_FEATURE_LEVEL_10_0: return "10_0";
    case D3D_FEATURE_LEVEL_9_3: return "9_3";
    default: return "?";
    }
}

} // namespace

void D3d::log_adapters() {
    if (!factory_) return;
    for (UINT i = 0;; ++i) {
        IDXGIAdapter1* a = nullptr;
        if (FAILED(factory_->EnumAdapters1(i, &a))) break;
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        // Description ist UTF-16 → UTF-8 für sinnerhaltendes Logging.
        char name[128] = {};
        WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, name, sizeof(name), nullptr, nullptr);
        std::string line = std::string("adapter[") + std::to_string(i) + "]: '" + name +
                           "' vendor=0x" + hex2(d.VendorId) + " device=0x" + hex2(d.DeviceId) +
                           " luid=" + hex2(d.AdapterLuid.LowPart) + ":" + hex2(d.AdapterLuid.HighPart);
        // RAM-Totalitäten aus dem DESC — das sind die Task-Manager-Zahlen
        // (dedizierte VRAM / dedizierter System-RAM / shared RAM).
        line += " | ded-VRAM " + mb(d.DedicatedVideoMemory) +
                " ded-RAM " + mb(d.DedicatedSystemMemory) +
                " shared " + mb(d.SharedSystemMemory);
        // Segment-Budgets/-Nutzung (IDXGIAdapter3 kann fehlen → nur wenn QI
        // klappt). Segment 0 = local (VRAM), 1 = non-local (shared RAM).
        // Hinweis: CurrentUsage ist der Stand zum Abfragezeitpunkt — vor
        // aller Allokation (und bei WARP nutzt gar nichts das VRAM).
        IDXGIAdapter3* a3 = nullptr;
        if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a3)))) {
            for (UINT seg = 0; seg <= 1; ++seg) {
                DXGI_QUERY_VIDEO_MEMORY_INFO vi{};
                if (SUCCEEDED(a3->QueryVideoMemoryInfo(seg, (DXGI_MEMORY_SEGMENT_GROUP)seg, &vi)))
                    line += (seg == 0 ? " | local " : " | shared ") + mb(vi.Budget) +
                            " Budget, " + mb(vi.CurrentUsage) + " genutzt";
            }
            a3->Release();
        }
        log::info(line);
        a->Release();
    }
}

bool D3d::init(HWND hwnd, UINT width, UINT height, std::string* error) {
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory_)))) {
        if (error) *error = "CreateDXGIFactory1 fehlgeschlagen";
        return false;
    }
    log::info("dxgi factory ok");
    log_adapters();

    // Device: ilk Adapter der Reihe probieren, dann Default-GPU, dann WARP.
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_9_1;
    HRESULT dev_hr = E_FAIL;
    for (UINT i = 0;; ++i) {
        IDXGIAdapter1* a = nullptr;
        if (FAILED(factory_->EnumAdapters1(i, &a))) break;
        // Testrunde 7 (Gemini/Spec): bei explizitem Adapter MUSS DriverType
        // D3D_DRIVER_TYPE_UNKNOWN sein — HARDWARE + pAdapter≠null gab immer
        // E_INVALIDARG (die Ursache für "jeder Adapter failed" in Runde 1).
        dev_hr = D3D11CreateDevice(a, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels,
                                   (UINT)std::size(levels), D3D11_SDK_VERSION, &device_,
                                   &got, &ctx_);
        if (SUCCEEDED(dev_hr)) {
            adapter_ = a; // hält Referenz
            log::info("d3d11 device: adapter[" + std::to_string(i) +
                      "] (DriverType=UNKNOWN), Feature-Level " + feature_level_str(got));
            break;
        }
        log::info("d3d11 device: adapter[" + std::to_string(i) + "] failed (" +
                  hr_str(dev_hr) + ")");
        a->Release();
    }
    // Zweite Stufe (Bestandteil der Kette): DXGI darf das Default-GPU selbst
    // wählen (pAdapter=nullptr + HARDWARE) — fing den Fall ab, als die
    // expliziten Adapter noch HARDWARE+Adapter waren (Testrunde 1/2).
    if (!device_) {
        dev_hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels,
                                   (UINT)std::size(levels), D3D11_SDK_VERSION, &device_,
                                   &got, &ctx_);
        if (SUCCEEDED(dev_hr))
            log::info("d3d11 device: Default-GPU (pAdapter=null) HARDWARE, Feature-Level " +
                      std::string(feature_level_str(got)));
        else
            log::info("d3d11 device: Default-GPU HARDWARE fehlgeschlagen (" + hr_str(dev_hr) + ")");
    }

    if (!device_) {
        warp_ = true;
        dev_hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels,
                                   (UINT)std::size(levels), D3D11_SDK_VERSION, &device_,
                                   &got, &ctx_);
        if (FAILED(dev_hr)) {
            if (error) *error = "D3D11CreateDevice (HARDWARE+WARP) fehlgeschlagen: " + hr_str(dev_hr);
            return false;
        }
        log::warn("d3d11 device: WARP (Software-Rasterizer), Feature-Level " +
                  std::string(feature_level_str(got)) + " — kein Hardware-Adapter verfügbar");
    }

    // Swapchain (FLIP_DISCARD, BGRA8).
    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.SampleDesc = {1, 0};
    scd.BufferCount = 2;
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.Width = width;
    scd.Height = height;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    HRESULT hr = factory_->CreateSwapChainForHwnd(device_, hwnd, &scd, nullptr, nullptr, &swap_);
    if (FAILED(hr)) {
        scd.Flags = 0;
        hr = factory_->CreateSwapChainForHwnd(device_, hwnd, &scd, nullptr, nullptr, &swap_);
    }
    if (FAILED(hr)) {
        if (error) *error = "CreateSwapChainForHwnd fehlgeschlagen: " + hr_str(hr);
        return false;
    }
    swap_flags_ = scd.Flags;
    if (swap_flags_ & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
        IDXGISwapChain2* sc2 = nullptr;
        if (SUCCEEDED(swap_->QueryInterface(IID_PPV_ARGS(&sc2))) && sc2) {
            sc2->SetMaximumFrameLatency(1);
            frame_waitable_ = sc2->GetFrameLatencyWaitableObject();
            sc2->Release();
            if (frame_waitable_) {
                log::info("swapchain: frame-latency waitable (max=1)");
            }
        }
    }
    factory_->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

    ID3D11Texture2D* back = nullptr;
    hr = swap_->GetBuffer(0, IID_PPV_ARGS(&back));
    if (SUCCEEDED(hr)) {
        device_->CreateRenderTargetView(back, nullptr, &rtv_);
        back->Release();
    }
    if (!rtv_) {
        if (error) *error = "RenderTargetView fehlgeschlagen: " + hr_str(hr);
        return false;
    }
    width_ = width;
    height_ = height;
    log::info("swapchain: " + std::to_string(width) + "x" + std::to_string(height) +
              " BGRA8 FLIP_DISCARD x2" + (warp_ ? " (WARP)" : ""));
    return true;
}

void D3d::resize(UINT width, UINT height) {
    if (!swap_ || width == 0 || height == 0) return;
    if (width == width_ && height == height_) return;
    log::trace("swapchain resize: " + std::to_string(width_) + "x" + std::to_string(height_) +
               " → " + std::to_string(width) + "x" + std::to_string(height));

    if (rtv_) { rtv_->Release(); rtv_ = nullptr; }
    HRESULT hr = swap_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, swap_flags_);
    if (FAILED(hr)) {
        log::error("ResizeBuffers fehlgeschlagen: " + hr_str(hr));
        return;
    }
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(swap_->GetBuffer(0, IID_PPV_ARGS(&back)))) {
        device_->CreateRenderTargetView(back, nullptr, &rtv_);
        back->Release();
    }
    width_ = width;
    height_ = height;
}

void D3d::clear(UINT32 argb) {
    if (!ctx_ || !rtv_) return;
    // Testrunde 7 (Gemini): ClearRenderTargetView erwartet immer (R,G,B,A) —
    // die Runtime swizzelt für DXGI_FORMAT_B8G8R8A8_UNORM automatisch. Vorher
    // waren R und B vertauscht (beim grauen #1E1E1E nicht aufgefallen).
    const float c[4] = {
        ((argb >> 16) & 0xFF) / 255.0f, // R
        ((argb >> 8) & 0xFF) / 255.0f,  // G
        ((argb >> 0) & 0xFF) / 255.0f,  // B
        1.0f,
    };
    ctx_->ClearRenderTargetView(rtv_, c); // mingw: 2-Arg-Overload (ohne Rects)
}

void D3d::present() {
    if (swap_) swap_->Present(1, 0); // vsync
}

void D3d::wait_for_frame(DWORD timeout_ms) {
    if (frame_waitable_) {
        WaitForSingleObjectEx(frame_waitable_, timeout_ms, TRUE);
    }
}

void D3d::render_solid(UINT32 argb) {
    clear(argb);
    present();
}

void D3d::log_video_memory(const char* tag) {
    if (!device_) return;
    // Adapter unabhängig von der Device-Stufe (explizit oder Default-GPU):
    // über die Device-Kette IDXGIDevice → GetAdapter → IDXGIAdapter3.
    IDXGIDevice* dxgi_dev = nullptr;
    if (FAILED(device_->QueryInterface(IID_PPV_ARGS(&dxgi_dev))) || !dxgi_dev) return;
    IDXGIAdapter* base = nullptr;
    if (SUCCEEDED(dxgi_dev->GetAdapter(&base)) && base) {
        IDXGIAdapter3* a3 = nullptr;
        if (SUCCEEDED(base->QueryInterface(IID_PPV_ARGS(&a3))) && a3) {
            for (UINT seg = 0; seg <= 1; ++seg) {
                DXGI_QUERY_VIDEO_MEMORY_INFO vi{};
                if (SUCCEEDED(a3->QueryVideoMemoryInfo(seg, (DXGI_MEMORY_SEGMENT_GROUP)seg, &vi)))
                    log::info(std::string("vram [") + (tag ? tag : "") + "] " +
                              (seg == 0 ? "local: " : "shared: ") + mb(vi.Budget) +
                              " Budget, " + mb(vi.CurrentUsage) + " genutzt");
            }
            a3->Release();
        }
        base->Release();
    }
    dxgi_dev->Release();
}

void D3d::shutdown() {
    if (frame_waitable_) { CloseHandle(frame_waitable_); frame_waitable_ = nullptr; }
    if (rtv_) { rtv_->Release(); rtv_ = nullptr; }
    if (swap_) { swap_->Release(); swap_ = nullptr; }
    if (ctx_) { ctx_->Release(); ctx_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    if (adapter_) { adapter_->Release(); adapter_ = nullptr; }
    if (factory_) { factory_->Release(); factory_ = nullptr; }
    log::info("d3d11: freigegeben (rtv/swapchain/ctx/device/adapter/factory)");
}

} // namespace winterm::render
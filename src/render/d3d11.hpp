// D3D11-Device + DXGI-Swapchain für winterm (us_004, Task 002).
//
// Design-Entscheidungen (Kickoff 2026-12-20, in der Story dokumentiert):
//  - Adapter-Enumeration wird VOLLSTÄNDIG geloggt (Name, Vendor/Device,
//    VRAM-Budget via IDXGIAdapter3) — Andreas' 4090-System hat knapp VRAM/RAM,
//    die Auswahl muss aus dem Log nachvollziehbar sein.
//  - Device: HARDWARE (erster Adapter, der klappt) → Fallback WARP,
//    jeweils mit HRESULT+Begründung im Log.
//  - Swapchain: FLIP_DISCARD, BGRA8, 2 Buffer; ResizeBuffers bei Pixel-Änderung.
//  - Rendering passiert NUR im Render-Thread (dirty-getriggert); der
//    Fenster-Thread mutate nichts hieran.
#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include <dxgi1_2.h> // IDXGISwapChain1
#include <dxgi1_3.h> // IDXGISwapChain2, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT
#include <dxgi1_4.h> // IDXGIFactory4, IDXGIAdapter3, QueryVideoMemoryInfo

#include <string>

namespace winterm::render {

class D3d {
public:
    // Erstellt Device + Swapchain für hwnd. width/height = Client-Pixel.
    // error: Diagnose bei Fehlschlag. Idempotent-ready() als Guard.
    bool init(HWND hwnd, UINT width, UINT height, std::string* error);

    // ResizeBuffers + RTV-Neuerstellung; No-op wenn Größe unverändert.
    // Thread: Render-Thread.
    void resize(UINT width, UINT height);

    // Einfarbiger Frame + Present (Gate-A-Testfeld; ab Task 004 rendert das
    // GridRenderer selbst — clear()/present() sind dann die Bausteine).
    // argb = 0xAARRGGBB.
    void render_solid(UINT32 argb);
    void clear(UINT32 argb);   // ClearRenderTargetView, kein Present
    void present();            // Present(1, 0) = vsync
    void wait_for_frame(DWORD timeout_ms = 100); // Frame-Latency Waitable Object (max=1)

    // Zugriffe für den GridRenderer (Task 004) + Logging.
    ID3D11Device* device() const { return device_; }
    ID3D11RenderTargetView* rtv() const { return rtv_; }
    int width_px() const { return (int)width_; }
    int height_px() const { return (int)height_; }

    // Segment-Budget/-Nutzung neu loggen (z. B. nach Font-Init — Kickoff:
    // "Task 003 loggt den Stand nach der Font-Initialisierung erneut").
    void log_video_memory(const char* tag);

    // Gibt alle COM-Objekte in safe order frei (Task 005: Shutdown-Kette).
    void shutdown();

    bool ready() const { return device_ != nullptr; }

private:
    void log_adapters();

    IDXGIFactory4* factory_ = nullptr;
    IDXGIAdapter1* adapter_ = nullptr;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    IDXGISwapChain1* swap_ = nullptr;
    ID3D11RenderTargetView* rtv_ = nullptr;
    UINT width_ = 0, height_ = 0;
    UINT swap_flags_ = 0;
    HANDLE frame_waitable_ = nullptr;
    bool warp_ = false;
};

} // namespace winterm::render
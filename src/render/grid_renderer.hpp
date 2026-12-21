// Grid→Screen für winterm (us_004, Task 004).
//
// Zeichnet das sichtbare VT-Grid in die D3D11-Backbuffer:
//  - Hintergrund-Rechtecke pro Zelle (16/256/Truecolor via Text::color)
//  - Glyphen als Sprites aus dem Text-Glyphen-Atlas (Vertex-Farbe × Atlas-Alpha)
//  - Wide-Zeichen (us_003's wide-Flag) auf 2 Zellen gestreckt
//  - Unterstrich, Inverse, Bold/Italic (Face-Wahl via Text::glyph)
//  - Block-Cursor, blinkt 500ms, respektiert DECCTCEM (vt.cursor_visible())
//
// Rendering: ein Sprite-Batch (Dynamic-VB/IB + Pass-Through-VS + Sampling-PS,
// premultiplied Alpha). Full-Repaint pro dirty-Frame — Inkremental/Dirty-Rects
// kommen bewusst erst mit us_007 (TUI-Performance).
//
// Default-Farbschema wie ansi.cpp: fg==7 / bg==0 bedeuten "nicht gesetzt" →
// Terminal-Fg/-Bg (hellgrau auf dunkelgrau). Inverse vertauscht beides.
#pragma once

#include "render/d3d11.hpp"
#include "render/text.hpp"
#include "vt/vt.hpp"

#include <d3d11.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace winterm::render {

struct Selection {
    bool active = false;
    int start_col = 0, start_row = 0;
    int end_col = 0, end_row = 0;

    bool operator==(const Selection& o) const = default;

    bool contains(int col, int row) const {
        if (!active) return false;
        int r0 = start_row, c0 = start_col;
        int r1 = end_row, c1 = end_col;
        if (r0 > r1 || (r0 == r1 && c0 > c1)) {
            int tr = r0; r0 = r1; r1 = tr;
            int tc = c0; c0 = c1; c1 = tc;
        }
        if (row < r0 || row > r1) return false;
        if (r0 == r1) return col >= c0 && col <= c1;
        if (row == r0) return col >= c0;
        if (row == r1) return col <= c1;
        return true;
    }
};

class GridRenderer {
public:
    // Kompiliert Shader, baut PSO + Batch-Buffer. device/text müssen leben.
    bool init(ID3D11Device* device, Text& text, std::string* error);
    void shutdown();

    // Inkrementelles Frame-Building (unter vt_mutex) + lockfreies Present.
    bool build_frame(const D3d& d3d, vt::Grid& grid, bool cursor_visible,
                     const Selection* sel = nullptr, int scroll_offset = 0,
                     std::string_view hud_text = {});
    void present_frame(D3d& d3d);
    void invalidate_cache() { cache_cols_ = 0; cache_rows_ = 0; }

    // Convenience: build_frame + present_frame.
    void render(D3d& d3d, vt::Grid& grid, bool cursor_visible,
                const Selection* sel = nullptr, int scroll_offset = 0,
                std::string_view hud_text = {});

private:
    struct Vertex {
        float x, y;       // Bildschirm-Pixel
        float u, v;       // Atlas-UV (Solid-Quads:weißes Texel bei 0,0)
        float r, g, b, a; // Vertex-Farbe (0..1)
    };

    bool ensure_capacity(size_t quads);
    void push_quad_to(std::vector<Vertex>& dst, float x, float y, float w, float h,
                      uint32_t argb, bool sprite, const Glyph* g) const;
    void build_row(int row, int vis_cols, int vis_rows, int cw, int ch,
                   float margin_x, float margin_y, const vt::Grid& grid,
                   bool has_cursor, const Selection* sel, int scroll_offset);
    void flush(D3d& d3d);

    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    Text* text_ = nullptr;

    ID3D11VertexShader* vs_ = nullptr;
    ID3D11PixelShader* ps_ = nullptr;
    ID3D11InputLayout* layout_ = nullptr;
    ID3D11RasterizerState* raster_ = nullptr;
    ID3D11BlendState* blend_ = nullptr;
    ID3D11SamplerState* sampler_ = nullptr;
    ID3D11Buffer* vb_ = nullptr;
    ID3D11Buffer* ib_ = nullptr;
    size_t quad_cap_ = 0; // Kapazität in Quads (VB/IB grown together)

    Vertex* stage_ = nullptr; // CPU-Staging (quad_cap_*4 Vertex)
    size_t quads_ = 0;        // Quads im laufenden Frame
    float vp_w_ = 1, vp_h_ = 1; // Client-Pixel (Pixel→NDC in push_quad)
    bool logged_first_ = false;

    // Zeilen-Vertex-Cache (us_007): unveränderte Zeilen werden per memcpy übernommen.
    std::vector<std::vector<Vertex>> row_cache_;
    int cache_cols_ = 0, cache_rows_ = 0, cache_cw_ = 0, cache_ch_ = 0;
    int cache_vp_w_ = 0, cache_vp_h_ = 0, cache_atlas_w_ = 0, cache_atlas_h_ = 0;
    uint64_t cache_atlas_gen_ = 0;
    int cache_scroll_offset_ = -1;
    bool cache_ligatures_ = false;
    bool cache_has_cursor_ = false;
    int cache_cursor_row_ = -1, cache_cursor_col_ = -1;
    Selection cache_sel_{};
    int last_vis_cols_ = 0, last_vis_rows_ = 0, last_cw_ = 0, last_ch_ = 0;
    int last_cx_ = 0, last_cy_ = 0;
    bool last_cursor_vis_ = true;
};

} // namespace winterm::render
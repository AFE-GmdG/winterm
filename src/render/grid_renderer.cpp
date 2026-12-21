// Grid→Screen (siehe grid_renderer.hpp).
#include "render/grid_renderer.hpp"

#include "logging/log.hpp"

#include <d3dcompiler.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace winterm::render {
namespace {

// Terminal-Defaults (Gate-A-Farbe + helle Schrift; s. ansi.cpp-Konvention:
// fg==7 / bg==0 = "nicht gesetzt").
constexpr uint32_t kTermBg = 0xFF1E1E1E;
constexpr uint32_t kDefaultFg = 0xFFC0C0C0;
constexpr uint32_t kSelectBg = 0xFF264F78;
constexpr uint32_t kSelectFg = 0xFFFFFFFF;

const char* kVsSrc = R"HLSL(
struct VSIn { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 color : COLOR0; };
struct PSIn { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 color : COLOR0; };
PSIn VSMain(VSIn i) { return i; }
)HLSL";

const char* kPsSrc = R"HLSL(
Texture2D atlas : register(t0);
SamplerState samp : register(s0);
struct PSIn { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 color : COLOR0; };
float4 PSMain(PSIn i) : SV_Target {
    float4 t = atlas.Sample(samp, i.uv);
    return float4(t.rgb * i.color.rgb * i.color.a, t.a * i.color.a);
}
)HLSL";

std::string hr_str(HRESULT hr) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)hr);
    return buf;
}

} // namespace

bool GridRenderer::init(ID3D11Device* device, Text& text, std::string* error) {
    device_ = device;
    if (device_) device_->AddRef();
    if (device_) device_->GetImmediateContext(&ctx_);
    text_ = &text;

    ID3DBlob* blob = nullptr;
    ID3DBlob* err = nullptr;
    if (FAILED(D3DCompile(kVsSrc, std::strlen(kVsSrc), nullptr, nullptr, nullptr,
                          "VSMain", "vs_5_0", 0, 0, &blob, &err)) || !blob) {
        if (error) *error = "VS-Kompilierung: " + (err ? (char*)err->GetBufferPointer() : hr_str(E_FAIL));
        if (blob) blob->Release();
        if (err) err->Release();
        return false;
    }
    if (FAILED(device_->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(),
                                          nullptr, &vs_))) {
        if (error) *error = "CreateVertexShader fehlgeschlagen";
        blob->Release();
        if (err) err->Release();
        return false;
    }

    // Testrunde 6 (Log 2636 — Pipeline lief, Fenster blieb grau): Position
    // ist 2D! Mit R32G32B32A32 las die Signatur x,y,u,v als float4-Position
    // → clip.w = v (Atlas-UV ~0.0005) → Perspective-Division schickte ALLES
    // hinter die Kamera. R32G32 = (x,y), z=0/w=1 sind Default.
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"SV_Position", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    // VS-Bytecode bleibt bis HIER lebend: CreateInputLayout parst die
    // Signatur draus (Testrunde 4, Log 14944: nullptr/0 → E_INVALIDARG).
    HRESULT il_hr = device_->CreateInputLayout(layout, 3, blob->GetBufferPointer(),
                                               blob->GetBufferSize(), &layout_);
    if (FAILED(il_hr)) {
        if (error) *error = "CreateInputLayout fehlgeschlagen: " + hr_str(il_hr);
        blob->Release();
        if (err) err->Release();
        return false;
    }
    blob->Release();

    if (FAILED(D3DCompile(kPsSrc, std::strlen(kPsSrc), nullptr, nullptr, nullptr,
                          "PSMain", "ps_5_0", 0, 0, &blob, &err)) || !blob) {
        if (error) *error = "PS-Kompilierung: " + (err ? (char*)err->GetBufferPointer() : hr_str(E_FAIL));
        if (blob) blob->Release();
        if (err) err->Release();
        return false;
    }
    if (FAILED(device_->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(),
                                          nullptr, &ps_))) {
        if (error) *error = "CreatePixelShader fehlgeschlagen";
        blob->Release();
        if (err) err->Release();
        return false;
    }
    blob->Release();
    if (err) { err->Release(); err = nullptr; }
    log::info("grid-renderer: vs/ps kompiliert (vs_5_0/ps_5_0, premultiplied)");

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(device_->CreateRasterizerState(&rd, &raster_))) {
        if (error) *error = "CreateRasterizerState fehlgeschlagen";
        return false;
    }

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;            // premultiplied
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device_->CreateBlendState(&bd, &blend_))) {
        if (error) *error = "CreateBlendState fehlgeschlagen";
        return false;
    }

    // Testrunde 5 (Log 24104): {}-Initialisierung ließ MinLOD/MaxLOD/
    // Anisotropie/BorderColor auf 0 — auf diesem System wirft das
    // E_INVALIDARG (Muster: dieses D3D11 liebt explizite Descs).
    // Jetzt alle Felder explizit + Fallback auf D3D11_SAMPLER_DESC_DEFAULT.
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MipLODBias = 0;
    sd.MaxAnisotropy = 1;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MinLOD = 0;
    sd.MaxLOD = 3.402823e+38F; // D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
    sd.BorderColor[0] = sd.BorderColor[1] = sd.BorderColor[2] = sd.BorderColor[3] = 1.0F;
    HRESULT smp_hr = device_->CreateSamplerState(&sd, &sampler_);
    if (FAILED(smp_hr)) {
        log::warn("grid-renderer: SamplerState (explizit) " + hr_str(smp_hr) +
                  " — Fallback D3D11_DEFAULT (CD3D11-Helper)");
        CD3D11_SAMPLER_DESC dflt(D3D11_DEFAULT);
        if (FAILED(device_->CreateSamplerState(&dflt, &sampler_))) {
            if (error) *error = "CreateSamplerState (auch DEFAULT) fehlgeschlagen: " + hr_str(smp_hr);
            return false;
        }
    }

    if (!ensure_capacity(120 * 30 * 4)) { // initiale Grid-Größe + Factor
        if (error) *error = "Batch-Buffer fehlgeschlagen";
        return false;
    }
    return true;
}

bool GridRenderer::ensure_capacity(size_t quads) {
    if (quad_cap_ >= quads) return true;
    const size_t new_cap = std::max(quads, quad_cap_ * 2);

    if (vb_) { vb_->Release(); vb_ = nullptr; }
    if (ib_) { ib_->Release(); ib_ = nullptr; }
    delete[] stage_;
    stage_ = nullptr;

    D3D11_BUFFER_DESC vb_desc{};
    vb_desc.ByteWidth = (UINT)(new_cap * 4 * sizeof(Vertex));
    vb_desc.Usage = D3D11_USAGE_DYNAMIC;
    vb_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vb_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateBuffer(&vb_desc, nullptr, &vb_))) return false;

    D3D11_BUFFER_DESC ib_desc{};
    ib_desc.ByteWidth = (UINT)(new_cap * 6 * sizeof(UINT));
    ib_desc.Usage = D3D11_USAGE_DYNAMIC;
    ib_desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ib_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ib_desc.StructureByteStride = 0;
    if (FAILED(device_->CreateBuffer(&ib_desc, nullptr, &ib_))) return false;

    // Index-Muster einmalig befüllen: pro Quad 0,1,2 / 2,3,0.
    std::vector<UINT> idx(new_cap * 6);
    for (size_t q = 0; q < new_cap; ++q) {
        const UINT b = (UINT)(q * 4);
        UINT* o = &idx[q * 6];
        o[0] = b; o[1] = b + 1; o[2] = b + 2;
        o[3] = b + 2; o[4] = b + 3; o[5] = b;
    }
    D3D11_MAPPED_SUBRESOURCE ms{};
    if (FAILED(ctx_->Map(ib_, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return false;
    std::memcpy(ms.pData, idx.data(), idx.size() * sizeof(UINT));
    ctx_->Unmap(ib_, 0);

    stage_ = new Vertex[new_cap * 4];
    quad_cap_ = new_cap;
    log::info("grid-batch: Kapazität " + std::to_string(new_cap) + " Quads (" +
              std::to_string(vb_desc.ByteWidth / 1024) + " KB VB, " +
              std::to_string(ib_desc.ByteWidth / 1024) + " KB IB)");
    return true;
}

void GridRenderer::push_quad_to(std::vector<Vertex>& dst, float x, float y, float w, float h,
                                uint32_t argb, bool sprite, const Glyph* g) const {
    const float sx = 2.0f / vp_w_;
    const float sy = -2.0f / vp_h_;

    const float aw = (float)text_->atlas_w(), ah = (float)text_->atlas_h();
    float u0, v0, u1, v1;
    if (sprite && g && g->w > 0) {
        u0 = (g->x + 0.5f) / aw;
        v0 = (g->y + 0.5f) / ah;
        u1 = (g->x + g->w - 0.5f) / aw;
        v1 = (g->y + g->h - 0.5f) / ah;
    } else {
        u0 = v0 = 0.5f / aw;
        u1 = v1 = 0.5f / ah;
    }

    const float r = ((argb >> 16) & 0xFF) / 255.0f;
    const float gcol = ((argb >> 8) & 0xFF) / 255.0f;
    const float b = (argb & 0xFF) / 255.0f;
    const float a = ((argb >> 24) & 0xFF) / 255.0f;

    const size_t base = dst.size();
    dst.resize(base + 4);
    Vertex* v = &dst[base];
    v[0] = {x * sx - 1.0f, 1.0f + y * sy, u0, v0, r, gcol, b, a};
    v[1] = {(x + w) * sx - 1.0f, 1.0f + y * sy, u1, v0, r, gcol, b, a};
    v[2] = {(x + w) * sx - 1.0f, 1.0f + (y + h) * sy, u1, v1, r, gcol, b, a};
    v[3] = {x * sx - 1.0f, 1.0f + (y + h) * sy, u0, v1, r, gcol, b, a};
}

void GridRenderer::flush(D3d& d3d) {
    if (!quads_ || !vb_) return;
    // Testrunde 7 (Gemini Bug 2): Atlas-Upload (CPU-Shadow → Textur + Unmap)
    // MUSS vor dem Binden/Zeichnen erfolgen — sonst samplet der PS eine
    // (halb)leere Textur (Alpha 0 → jedes Quad komplett transparent).
    if (text_) text_->flush_atlas();
    D3D11_MAPPED_SUBRESOURCE ms{};
    if (FAILED(ctx_->Map(vb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
    std::memcpy(ms.pData, stage_, quads_ * 4 * sizeof(Vertex));
    ctx_->Unmap(vb_, 0);

    const UINT stride = (UINT)sizeof(Vertex), offset = 0;
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->IASetVertexBuffers(0, 1, &vb_, &stride, &offset);
    ctx_->IASetInputLayout(layout_);
 ctx_->IASetIndexBuffer(ib_, DXGI_FORMAT_R32_UINT, 0);
    ctx_->VSSetShader(vs_, nullptr, 0);
    ctx_->PSSetShader(ps_, nullptr, 0);
    ID3D11ShaderResourceView* srv = text_->atlas_srv();
    ctx_->PSSetShaderResources(0, 1, &srv);
    ctx_->PSSetSamplers(0, 1, &sampler_);
    ctx_->OMSetBlendState(blend_, nullptr, 0xFFFFFFFF);
    ID3D11RenderTargetView* rtv = d3d.rtv();
    ctx_->OMSetRenderTargets(1, &rtv, nullptr);
    ctx_->RSSetState(raster_);
    ctx_->DrawIndexed((UINT)quads_ * 6, 0, 0);
}

void GridRenderer::build_row(int row, int vis_cols, int vis_rows, int cw, int ch,
                             float margin_x, float margin_y, const vt::Grid& grid,
                             bool has_cursor, const Selection* sel, int scroll_offset) {
    (void)vis_rows;
    auto& dst = row_cache_[(size_t)row];
    dst.clear();

    const auto is_op_char = [](uint32_t cp) {
        return cp == '-' || cp == '=' || cp == '>' || cp == '<' || cp == '!' ||
               cp == ':' || cp == '/' || cp == '*' || cp == '+' || cp == '&' ||
               cp == '|' || cp == '~' || cp == '.';
    };

    int skip_glyph_cols = 0;
    const int abs_row = grid.alt_active()
        ? row
        : (grid.view_top() - std::clamp(scroll_offset, 0, grid.view_top()) + row);
    const float y = margin_y + (float)(row * ch);
    for (int col = 0; col < vis_cols; ++col) {
        const vt::Cell* c = grid.at_view(row, col, scroll_offset);
        if (!c) continue;

        const uint32_t base_fg = (c->attr.fg == 7) ? kDefaultFg : Text::color(c->attr.fg);
        const uint32_t base_bg = (c->attr.bg == 0) ? kTermBg : Text::color(c->attr.bg);
        const bool inv = c->attr.inverse;
        const bool is_cursor = has_cursor && row == grid.cy() && col == grid.cx();
        const bool selected = sel && sel->contains(col, abs_row);

        const bool block = (c->attr.bg != 0) || inv || is_cursor || selected;
        const uint32_t block_c = (selected && !is_cursor)
            ? kSelectBg
            : ((inv || is_cursor) ? base_fg : base_bg);
        uint32_t glyph_c = (selected && !is_cursor)
            ? kSelectFg
            : ((inv || is_cursor) ? base_bg : base_fg);
        if (c->attr.dim && !is_cursor && !selected) {
            const uint32_t a = (((glyph_c >> 24) & 0xFFu) * 140u) / 255u;
            glyph_c = (glyph_c & 0x00FFFFFFu) | (a << 24);
        }

        const float x = margin_x + (float)(col * cw);
        if (block) push_quad_to(dst, x, y, (float)cw, (float)ch, block_c, false, nullptr);
        if (c->attr.underline && !is_cursor)
            push_quad_to(dst, x, y + ch - 1, (float)cw, 1.0f, glyph_c, false, nullptr);

        if (skip_glyph_cols > 0) {
            --skip_glyph_cols;
            continue;
        }

        if (c->cp != 0 && !c->wide_cont) {
            const Glyph* g = nullptr;
            if (text_->ligatures() && !c->wide && c->extra_len == 0 &&
                !is_cursor && !selected && is_op_char(c->cp)) {
                for (int len = 3; len >= 2; --len) {
                    if (col + len > vis_cols) continue;
                    uint32_t ops[3] = {c->cp, 0, 0};
                    bool match = true;
                    for (int k = 1; k < len; ++k) {
                        const vt::Cell* nc = grid.at_view(row, col + k, scroll_offset);
                        const bool n_cur = has_cursor && row == grid.cy() && (col + k) == grid.cx();
                        const bool n_sel = sel && sel->contains(col + k, abs_row);
                        if (!nc || nc->wide || nc->wide_cont || nc->extra_len > 0 ||
                            n_cur || n_sel || !(nc->attr == c->attr) || !is_op_char(nc->cp)) {
                            match = false;
                            break;
                        }
                        ops[k] = nc->cp;
                    }
                    if (match) {
                        if ((g = text_->ligature_glyph(ops, (size_t)len, c->attr.bold, c->attr.italic))) {
                            skip_glyph_cols = len - 1;
                            break;
                        }
                    }
                }
            }
            if (!g && c->extra_len > 0) {
                uint32_t cps[7] = {c->cp};
                const size_t cnt = 1 + std::min<size_t>(c->extra_len, 6);
                for (size_t k = 1; k < cnt; ++k) cps[k] = c->extra[k - 1];
                g = text_->cluster_glyph(cps, cnt, c->attr.bold, c->attr.italic);
            }
            if (!g) {
                g = text_->glyph(c->cp, c->attr.bold, c->attr.italic);
            }

            if (g && g->w > 0 && g->h > 0) {
                const uint32_t draw_c = g->color
                    ? ((c->attr.dim && !is_cursor && !selected) ? ((140u << 24) | 0x00FFFFFFu) : 0xFFFFFFFFu)
                    : glyph_c;
                if (c->wide) {
                    const float box_w = (float)(2 * cw);
                    const float gw = std::min((float)g->w, box_w);
                    const float gx = x + (box_w - gw) * 0.5f;
                    push_quad_to(dst, gx, y + g->dy, gw, (float)g->h, draw_c, true, g);
                } else {
                    push_quad_to(dst, x + g->dx, y + g->dy, (float)g->w, (float)g->h, draw_c, true, g);
                }
            }
        }
    }
}

bool GridRenderer::build_frame(const D3d& d3d, vt::Grid& grid, bool cursor_visible,
                               const Selection* sel, int scroll_offset,
                               std::string_view hud_text) {
    if (!ctx_ || !text_ || !text_->metrics().cell_w) return false;
    if (d3d.width_px() <= 0 || d3d.height_px() <= 0) return false;
    const auto& m = text_->metrics();
    const int cw = m.cell_w, ch = m.cell_h;
    const int vis_cols = std::min(grid.cols(), d3d.width_px() / cw);
    const int vis_rows = std::min(grid.rows(), d3d.height_px() / ch);
    if (vis_cols <= 0 || vis_rows <= 0) return false;

    const float margin_x = (float)((d3d.width_px() - vis_cols * cw) / 2);
    const float margin_y = (float)((d3d.height_px() - vis_rows * ch) / 2);
    vp_w_ = (float)std::max(1, d3d.width_px());
    vp_h_ = (float)std::max(1, d3d.height_px());

    const bool blink_on = ((GetTickCount64() / 500) & 1) == 0;
    const bool has_cursor = (scroll_offset == 0) && cursor_visible && blink_on &&
                            grid.cy() < vis_rows && grid.cx() < vis_cols;
    const Selection cur_sel = sel ? *sel : Selection{};
    const int aw_before = text_->atlas_w();
    const int ah_before = text_->atlas_h();
    const uint64_t gen_before = text_->atlas_generation();

    bool full_rebuild =
        (vis_cols != cache_cols_ || vis_rows != cache_rows_ ||
         cw != cache_cw_ || ch != cache_ch_ ||
         d3d.width_px() != cache_vp_w_ || d3d.height_px() != cache_vp_h_ ||
         aw_before != cache_atlas_w_ || ah_before != cache_atlas_h_ ||
         gen_before != cache_atlas_gen_ ||
         scroll_offset != cache_scroll_offset_ ||
         text_->ligatures() != cache_ligatures_ ||
         grid.all_dirty());

    if ((int)row_cache_.size() != vis_rows) {
        row_cache_.resize((size_t)vis_rows);
        full_rebuild = true;
    }

    std::vector<uint8_t> extra_dirty((size_t)vis_rows, 0);
    if (!full_rebuild) {
        if (has_cursor != cache_has_cursor_ ||
            (has_cursor && (grid.cy() != cache_cursor_row_ || grid.cx() != cache_cursor_col_))) {
            if (cache_cursor_row_ >= 0 && cache_cursor_row_ < vis_rows)
                extra_dirty[(size_t)cache_cursor_row_] = 1;
            if (grid.cy() >= 0 && grid.cy() < vis_rows)
                extra_dirty[(size_t)grid.cy()] = 1;
        }
        if (!(cur_sel == cache_sel_)) {
            const int base_abs = grid.alt_active()
                ? 0
                : (grid.view_top() - std::clamp(scroll_offset, 0, grid.view_top()));
            const auto mark_sel = [&](const Selection& s) {
                if (!s.active) return;
                const int vr0 = std::min(s.start_row, s.end_row) - base_abs;
                const int vr1 = std::max(s.start_row, s.end_row) - base_abs;
                if (vr1 < 0 || vr0 >= vis_rows) return;
                const int r0 = std::clamp(vr0, 0, vis_rows - 1);
                const int r1 = std::clamp(vr1, 0, vis_rows - 1);
                for (int r = r0; r <= r1; ++r) extra_dirty[(size_t)r] = 1;
            };
            mark_sel(cache_sel_);
            mark_sel(cur_sel);
        }
    }

    for (int row = 0; row < vis_rows; ++row) {
        if (full_rebuild || grid.is_row_dirty(row) || extra_dirty[(size_t)row]) {
            build_row(row, vis_cols, vis_rows, cw, ch, margin_x, margin_y,
                      grid, has_cursor, sel, scroll_offset);
        }
    }

    // Falls der Atlas während dieses Frames gewachsen ist oder zurückgesetzt wurde,
    // haben alle vorher gecachten Zeilen veraltete UVs → einmal komplett neu bauen.
    if (text_->atlas_generation() != gen_before ||
        text_->atlas_w() != aw_before || text_->atlas_h() != ah_before) {
        for (int row = 0; row < vis_rows; ++row) {
            build_row(row, vis_cols, vis_rows, cw, ch, margin_x, margin_y,
                      grid, has_cursor, sel, scroll_offset);
        }
    }

    std::vector<Vertex> hud_verts;
    if (!hud_text.empty()) {
        const float pad_x = (float)cw;
        const float pad_y = (float)std::max(4, ch / 3);
        const float box_w = (float)(hud_text.size() * (size_t)cw) + 2.0f * pad_x;
        const float box_h = (float)ch + 2.0f * pad_y;
        const float bx = std::max(4.0f, vp_w_ - box_w - (float)std::max(12, cw));
        const float by = std::max(4.0f, vp_h_ - box_h - (float)std::max(12, ch / 2));

        // 1px Cyan-Akzentrahmen + dunkle halbtransparente Füllung + fette weiße Schrift
        push_quad_to(hud_verts, bx - 1.0f, by - 1.0f, box_w + 2.0f, box_h + 2.0f, 0xCC38BDF8u, false, nullptr);
        push_quad_to(hud_verts, bx, by, box_w, box_h, 0xE018202Au, false, nullptr);
        for (size_t i = 0; i < hud_text.size(); ++i) {
            const uint32_t cp = static_cast<uint8_t>(hud_text[i]);
            if (cp <= ' ') continue;
            if (const Glyph* g = text_->glyph(cp, true, false)) {
                if (g->w > 0 && g->h > 0) {
                    const float gx = bx + pad_x + (float)(i * (size_t)cw) + g->dx;
                    const float gy = by + pad_y + g->dy;
                    push_quad_to(hud_verts, gx, gy, (float)g->w, (float)g->h, 0xFFFFFFFFu, true, g);
                }
            }
        }
    }

    size_t total_verts = 0;
    for (int row = 0; row < vis_rows; ++row) total_verts += row_cache_[(size_t)row].size();
    total_verts += hud_verts.size();
    const size_t total_quads = total_verts / 4;
    if (!ensure_capacity(std::max<size_t>(total_quads, 1))) return false;

    size_t voff = 0;
    for (int row = 0; row < vis_rows; ++row) {
        const auto& rv = row_cache_[(size_t)row];
        if (!rv.empty()) {
            std::memcpy(stage_ + voff, rv.data(), rv.size() * sizeof(Vertex));
            voff += rv.size();
        }
    }
    if (!hud_verts.empty()) {
        std::memcpy(stage_ + voff, hud_verts.data(), hud_verts.size() * sizeof(Vertex));
    }
    quads_ = total_quads;

    cache_cols_ = vis_cols;
    cache_rows_ = vis_rows;
    cache_cw_ = cw;
    cache_ch_ = ch;
    cache_vp_w_ = d3d.width_px();
    cache_vp_h_ = d3d.height_px();
    cache_atlas_w_ = text_->atlas_w();
    cache_atlas_h_ = text_->atlas_h();
    cache_atlas_gen_ = text_->atlas_generation();
    cache_scroll_offset_ = scroll_offset;
    cache_ligatures_ = text_->ligatures();
    cache_has_cursor_ = has_cursor;
    cache_cursor_row_ = grid.cy();
    cache_cursor_col_ = grid.cx();
    cache_sel_ = cur_sel;

    last_vis_cols_ = vis_cols;
    last_vis_rows_ = vis_rows;
    last_cw_ = cw;
    last_ch_ = ch;
    last_cx_ = grid.cx();
    last_cy_ = grid.cy();
    last_cursor_vis_ = cursor_visible;

    grid.clear_dirty();
    return true;
}

void GridRenderer::present_frame(D3d& d3d) {
    if (!ctx_ || d3d.width_px() <= 0 || d3d.height_px() <= 0) return;
    const D3D11_VIEWPORT vp{0, 0, (FLOAT)d3d.width_px(), (FLOAT)d3d.height_px(), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);

    d3d.clear(kTermBg);
    flush(d3d);
    d3d.present();

    if (!logged_first_) {
        logged_first_ = true;
        log::info("grid-render: erster Frame — " + std::to_string(last_vis_rows_) + "x" +
                  std::to_string(last_vis_cols_) + " Zellen sichtbar, " + std::to_string(quads_) +
                  " Quads, Zelle " + std::to_string(last_cw_) + "x" + std::to_string(last_ch_) + " px, Cursor " +
                  std::to_string(last_cx_) + "," + std::to_string(last_cy_) +
                  (last_cursor_vis_ ? " (sichtbar)" : " (DECCTCEM aus)"));
    }
}

void GridRenderer::render(D3d& d3d, vt::Grid& grid, bool cursor_visible,
                          const Selection* sel, int scroll_offset,
                          std::string_view hud_text) {
    if (build_frame(d3d, grid, cursor_visible, sel, scroll_offset, hud_text)) {
        present_frame(d3d);
    }
}

void GridRenderer::shutdown() {
    if (vb_) { vb_->Release(); vb_ = nullptr; }
    if (ib_) { ib_->Release(); ib_ = nullptr; }
    if (sampler_) { sampler_->Release(); sampler_ = nullptr; }
    if (blend_) { blend_->Release(); blend_ = nullptr; }
    if (raster_) { raster_->Release(); raster_ = nullptr; }
    if (layout_) { layout_->Release(); layout_ = nullptr; }
    if (ps_) { ps_->Release(); ps_ = nullptr; }
    if (vs_) { vs_->Release(); vs_ = nullptr; }
    delete[] stage_;
    stage_ = nullptr;
    quad_cap_ = 0;
    text_ = nullptr;
    if (ctx_) { ctx_->Release(); ctx_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    log::info("grid-renderer: freigegeben");
}

} // namespace winterm::render
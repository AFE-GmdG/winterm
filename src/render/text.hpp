// Font-/Text-Lage für winterm (us_004, Task 003).
//
// Design-Entscheidungen (Kickoff 2026-12-20, in der Story dokumentiert):
//  - Font-Resolution über Fallback-Kette: config font.family → Consolas →
//    Courier New. Die TATSÄCHLICH aufgelöste Familie wird geloggt.
//  - Zellmaß aus DWRITE_FONT_METRICS + Monospace-Advance ('A' vs. 'w' —
//    Abweichung = Warnung im Log, max() wird benutzt).
//  - Glyph-Atlas: IDWriteGlyphRunAnalysis::CreateAlphaTexture (CPU) →
//    EINE BGRA8-D3D11-Textur (USAGE_DYNAMIC). Wahre Quelle ist ein
//    CPU-Shadow-Buffer; flush_atlas() lädt ihn bei Bedarf in die Textur
//    (Map WRITE_DISCARD → Zeilenkopie → Unmap). Eine dauerhaft gemappte
//    Textur samplet im Pixel-Shader sonst Alpha 0 (alles unsichtbar).
//    Glyphen werden pro (Codepoint, bold, italic) einmal gerendert und
//    gecacht; bei Vollstand wächst der Atlas (Re-Render aller Glyphen).
//  - Fehlende Zeichen (Emoji/CJK): IDWriteFontFallback über
//    IDWriteFactory2::GetSystemFontFallback (dwrite_2.h; ein QI direkt an
//    der Factory schlägt bekanntlich fehl). Falls nicht verfügbar: kuratierte
//    Liste + Scan der System-Font-Collection (jeder Weg wird geloggt).
//  - font.ligatures ('liga'-Feature): Config-Schalter existiert ab hier und
//    wird geloggt; echte Ligatur-Shaping braucht Run-Zusammenhänge und
//    kommt mit us_006 (Pro-Glyphe-Atlas kann keine 'liga'-Sequenzen formen).
#pragma once

#include <d3d11.h>
#include <dwrite.h>
#include <dwrite_2.h> // IDWriteFactory2::GetSystemFontFallback / IDWriteFontFallback

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace winterm::render {

struct TextConfig {
    std::string family;      // gewünschte Familie (config font.family); leer = Default
    int size_pt = 14;        // config font.size (Punkt)
    bool ligatures = false;  // config font.ligatures (Default aus)
    UINT dpi = 0;            // 0 = GetDpiForSystem() / 96
};

// Aufgelöste Zellmaße in Pixel (DPI-bewusst: em_px = pt * dpi / 72).
struct TextMetrics {
    int cell_w = 10;         // Zellenbreite (Monospace-Advance, aufgerundet)
    int cell_h = 20;         // Zellenhöhe (Line-Spacing, aufgerundet)
    int baseline = 0;        // Baseline px vom Zell-Oberrand
    float em_px = 0;         // Schichtgröße in Pixel
    std::wstring resolved_family; // tatsächlich aufgelöste Familie
    bool fallback_used = false;   // true, wenn die Config-Familie fehlte
};

// Position eines Glyphen im Atlas + Setz-Offset relativ zur Zell-Ursprung
// (dx = leftSideBearing, dy = baseline + bounds.top — fertig zum Addieren auf
// die Zellposition).
struct Glyph {
    int x = 0, y = 0, w = 0, h = 0; // Atlas-Rechteck (w/h = 0 → nichts zeichnen)
    int dx = 0, dy = 0;
    bool color = false;            // true = vor-eingefärbtes COLR/CPAL-RGBA im Atlas
};

class Text {
public:
    // Erstellt DWrite-Factory, löst die Font-Kette auf, berechnet Zellmaß und
    // baut den Glyphen-Atlas auf device_. error: Diagnose bei Fehlschlag.
    bool init(ID3D11Device* device, const TextConfig& cfg, std::string* error);
    void shutdown();

    const TextMetrics& metrics() const { return metrics_; }

    // Liefert (oder rendert+cached) den Glyphen für cp. nullptr, wenn kein
    // Face der Kette den Codepoint kennt. Style-Auswahl: bold/italic →
    // schwereres/owliques Face der aufgelösten Familie.
    const Glyph* glyph(uint32_t cp, bool bold, bool italic);

    // Multi-Codepoint-Cluster (Combining, Skin-Tone, Flagge, ZWJ) shapen + cachen.
    const Glyph* cluster_glyph(const uint32_t* cps, size_t count, bool bold, bool italic);

    // Ligatur-Sequenz ('liga'/'calt') shapen; nullptr wenn der Font keine Ligatur bildet.
    const Glyph* ligature_glyph(const uint32_t* cps, size_t count, bool bold, bool italic);

    bool ligatures() const { return ligatures_; }

    // Lädt den CPU-Shadow-Buffer in die Atlas-Textur (Map WRITE_DISCARD →
    // Zeilenkopie → Unmap), damit die GPU samplen kann. muss VOR
    // PSSetShaderResources/DrawIndexed aufgerufen werden (GridRenderer::
    // flush). No-op, wenn seit dem letzten Upload nichts gepackt wurde.
    bool flush_atlas();

    // 16/256/Truecolor → ARGB (0xAARRGGBB), wie ansi.cpp es interpretiert:
    // <16 = xterm-Palette, 16..231 = 6x6x6-Würfel, 232..255 = Graustufen,
    // 0x1000000|RRGGBB = Truecolor.
    static uint32_t color(uint32_t index);

    ID3D11ShaderResourceView* atlas_srv() const { return atlas_srv_; }
    int atlas_w() const { return atlas_w_; }
    int atlas_h() const { return atlas_h_; }
    uint64_t atlas_generation() const { return atlas_generation_; }

private:
    enum Style : uint8_t { NORMAL = 0, BOLD = 1, ITALIC = 2, BOLD_ITALIC = 3 };

    struct CacheEntry {
        Glyph glyph;
        uint32_t cp = 0;
        uint8_t style = 0;
        IDWriteFontFace* face = nullptr; // Reference gehört dem Eintrag
    };

    struct ClusterEntry {
        Glyph glyph;
        std::vector<uint32_t> cps;
        uint8_t style = 0;
        bool ligature = false;
    };

    bool alloc_atlas_rect(int w, int h, int& out_x, int& out_y);
    bool pack_glyph_run(Glyph& out, const DWRITE_GLYPH_RUN& run);
    bool pack_cluster(ClusterEntry& e);
    // Glyphen eines Faces in den Atlas packen (Shelf-Allocator, 1px Rand).
    // false = Face kennt den Codepoint nicht (GetGlyphIndices == 0 / leer).
    bool pack_glyph(CacheEntry& e, IDWriteFontFace* face, Style style);
    // Fallback-Face für einen im Familien-Face fehlenden Codepoint
    // (IDWriteFontFallback, sonst System-Collection-Scan). gecacht pro cp.
    IDWriteFontFace* fallback_face(uint32_t cp);
    // Atlas-Textur anlegen + Shelf-Allocator zurücksetzen.
    bool create_atlas(int w, int h);
    // Alle gecachten Glyphen neu packen (nach Atlas-Wachstum).
    void rebuild_atlas();
    // Bei vollem 2048x2048-Atlas: Cache + CPU-Shadow leeren (Eviction).
    void reset_atlas();

    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    IDWriteFactory* factory_ = nullptr;
    IDWriteFactory2* factory2_ = nullptr;
    IDWriteTextAnalyzer* analyzer_ = nullptr;
    IDWriteFontCollection* coll_ = nullptr;
    IDWriteFontFamily* family_ = nullptr;
    IDWriteFontFace* faces_[4] = {nullptr, nullptr, nullptr, nullptr};
    IDWriteFontFallback* fb_ = nullptr;         // System-Fallback (IDWriteFactory2::GetSystemFontFallback)
    std::vector<IDWriteFontFace*> owned_faces_;   // Release in shutdown
    std::unordered_map<uint32_t, IDWriteFontFace*> fb_cache_; // cp → Fallback-Face

    TextMetrics metrics_;
    bool ligatures_ = false;
    int ascii_cache_[4][128] = {};
    std::unordered_map<uint64_t, size_t> cache_;  // (cp,style) → Index in entries_
    std::vector<CacheEntry> entries_;             // Re-Render-Reihenfolge
    std::unordered_map<std::string, size_t> cluster_cache_;
    std::vector<ClusterEntry> cluster_entries_;

    ID3D11Texture2D* atlas_ = nullptr;
    ID3D11ShaderResourceView* atlas_srv_ = nullptr;
    std::vector<uint8_t> atlas_cpu_; // CPU-Shadow (BGRA8, atlas_w_*atlas_h_*4) — wahre Quelle
    int atlas_cpu_stride_ = 0;       // Shadow-Zeilenbreite (packed = atlas_w_*4)
    bool atlas_dirty_ = false;       // Shadow geändert → Upload bei flush_atlas() fällig
    bool atlas_upload_logged_ = false;
    int atlas_w_ = 0, atlas_h_ = 0;
    uint64_t atlas_generation_ = 1;
    int cursor_x_ = 1, cursor_y_ = 1, row_h_ = 0; // Shelf-Allocator (1px Rand)
    int fail_logged_ = 0;   // Rate-Limit für pack_glyph-Fehlschlag-Diagnose

    float em_px_ = 0;
    // Testrunde 7 (Gemini): CreateGlyphRunAnalysis akzeptiert kein
    // RENDERING_MODE_DEFAULT (→ immer E_INVALIDARG). Konkreter Mode +
    // passende Textur werden einmalig in init() ermittelt.
    DWRITE_RENDERING_MODE rendering_mode_ = DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC;
    DWRITE_TEXTURE_TYPE texture_type_ = DWRITE_TEXTURE_CLEARTYPE_3x1;
};

} // namespace winterm::render
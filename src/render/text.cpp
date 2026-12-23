// Text-/Font-Lage (siehe text.hpp).
#include "render/text.hpp"

#include "logging/log.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace winterm::render {
namespace {

// UTF-16 → UTF-8 (Familiennamen können Nicht-ASCII enthalten; das Log ist UTF-8).
std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), n, nullptr, nullptr);
    return out;
}

// UTF-8 → UTF-16 (config-Werte kommen als UTF-8 aus dem YAML-Parser).
std::wstring to_wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

std::string hr_str(HRESULT h) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)h);
    return buf;
}

std::string hex_cp(uint32_t cp) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "U+%04X", cp);
    return buf;
}

// IIDs manuell (Project-Konvention, s. auch Guiddef-Hinweis unten): mingw's
// DEFINE_GUID ist im GCC-Pfad nur eine Deklaration OHNE Initialisator
// (guiddef.h) → nicht linkbar. Werte aus dwrite.h / dwrite_2.h.
const IID IID_IDWriteTextAnalysisSource_M = {0x688e1a58, 0x5094, 0x47c8,
                                             {0xad, 0xc8, 0xfb, 0xce, 0xa6, 0x0a, 0xe9, 0x2b}};
const IID IID_IDWriteTextAnalysisSink_M = {0x5810cd44, 0x0ca0, 0x4701,
                                           {0xb3, 0xfa, 0xbe, 0xc5, 0x18, 0x2a, 0xe4, 0xf6}};
const IID IID_IDWriteFactory2_M = {0x0439fc60, 0xca44, 0x4994,
                                   {0x8d, 0xee, 0x3a, 0x9a, 0xf7, 0xb7, 0x32, 0xec}};

// IDWriteTextAnalysisSource über einen festen UTF-16-Buffer — wird nur für
// IDWriteFontFallback::MapCharacters benötigt (System-Fallback-Mapping;
// Testrunde 7 / Gemini 5: Bezug über IDWriteFactory2::GetSystemFontFallback).
class AnalysisSource : public IDWriteTextAnalysisSource {
public:
    AnalysisSource(const WCHAR* text, UINT32 len) : text_(text), len_(len), refs_(1) {}
    virtual ~AnalysisSource() = default; // COM-Objekt wird per 'delete this' freigegeben

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDWriteTextAnalysisSource_M) {
            *ppv = static_cast<IDWriteTextAnalysisSource*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const LONG r = --refs_;
        if (r <= 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 position, const WCHAR** text, UINT32* text_len) override {
        if (position > len_) return E_INVALIDARG;
        *text = text_ + position;
        *text_len = len_ - position;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 position, const WCHAR** text, UINT32* text_len) override {
        if (position > len_) return E_INVALIDARG;
        *text = text_;
        *text_len = position;
        return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override {
        return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 position, UINT32* text_len, const WCHAR** locale) override {
        *text_len = (position <= len_) ? (len_ - position) : 0;
        *locale = L"en-us";
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 position, UINT32* text_len, IDWriteNumberSubstitution** substitution) override {
        *text_len = (position <= len_) ? (len_ - position) : 0;
        *substitution = nullptr;
        return S_OK;
    }

private:
    const WCHAR* text_;
    UINT32 len_;
    LONG refs_;
};

class ScriptSink : public IDWriteTextAnalysisSink {
public:
    DWRITE_SCRIPT_ANALYSIS sa{};
    bool has_sa = false;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDWriteTextAnalysisSink_M) {
            *ppv = static_cast<IDWriteTextAnalysisSink*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE SetScriptAnalysis(UINT32, UINT32, const DWRITE_SCRIPT_ANALYSIS* a) override {
        if (!has_sa && a) { sa = *a; has_sa = true; }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetLineBreakpoints(UINT32, UINT32, const DWRITE_LINE_BREAKPOINT*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetBidiLevel(UINT32, UINT32, UINT8, UINT8) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetNumberSubstitution(UINT32, UINT32, IDWriteNumberSubstitution*) override { return S_OK; }
};

// Name des Render-Mode fürs Log (Testrunde 7 / Gemini 1a).
const char* rendering_mode_str(DWRITE_RENDERING_MODE m) {
    switch (m) {
    case DWRITE_RENDERING_MODE_DEFAULT: return "DEFAULT";
    case DWRITE_RENDERING_MODE_ALIASED: return "ALIASED";
    case DWRITE_RENDERING_MODE_GDI_CLASSIC: return "GDI_CLASSIC";
    case DWRITE_RENDERING_MODE_GDI_NATURAL: return "GDI_NATURAL";
    case DWRITE_RENDERING_MODE_NATURAL: return "NATURAL";
    case DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC: return "NATURAL_SYMMETRIC";
    case DWRITE_RENDERING_MODE_OUTLINE: return "OUTLINE";
    default: return "?";
    }
}

// xterm-256-Palette (16 Basis + 6x6x6-Würfel + 24 Graustufen).
const uint32_t kBasic16[16] = {
    0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
    0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF,
};
const uint8_t kCubeLevels[6] = {0, 0x5F, 0x87, 0xAF, 0xD7, 0xFF};

// Kuratierte Fallback-Familien vor dem Blind-Scan (deterministisch + schnell).
const wchar_t* const kFallbackFamilies[] = {
    L"Segoe UI Emoji",     // Emoji
    L"Segoe UI Symbol",    // diverse Symbole
    L"Microsoft YaHei",    // CJK
    L"Yu Gothic UI",       // CJK (ja-Locale)
    L"Malgun Gothic",      // CJK (ko-Locale)
    L"Segoe UI",           // Rest-Western
};
constexpr int kFallbackFamilyCount = 6;
constexpr int kScanCap = 300;       // Blind-Scan-Cap (System hat ~300+ Families)
constexpr int kAtlasMax = 2048;     // Atlas-Cap (2048² BGRA8 = 16 MB VRAM)

} // namespace

uint32_t Text::color(uint32_t c) {
    if (c & 0x1000000u) return 0xFF000000u | (c & 0xFFFFFFu); // Truecolor
    if (c < 16) return 0xFF000000u | kBasic16[c];
    if (c < 232) {
        const uint32_t i = c - 16;
        const uint32_t r = kCubeLevels[i / 36], g = kCubeLevels[(i / 6) % 6], b = kCubeLevels[i % 6];
        return 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    if (c < 256) {
        const uint32_t v = 8 + 10 * (c - 232);
        return 0xFF000000u | (v << 16) | (v << 8) | v;
    }
    return 0xFF000000u;
}

bool Text::init(ID3D11Device* device, const TextConfig& cfg, std::string* error) {
    for (int s = 0; s < 4; ++s)
        for (int c = 0; c < 128; ++c)
            ascii_cache_[s][c] = -1;
    device_ = device;
    if (device_) device_->AddRef();
    if (device_) device_->GetImmediateContext(&ctx_);

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&factory_)))) {
        if (error) *error = "DWriteCreateFactory fehlgeschlagen";
        return false;
    }
    log::info("dwrite: factory ok");

    if (FAILED(factory_->GetSystemFontCollection(&coll_, FALSE))) {
        if (error) *error = "GetSystemFontCollection fehlgeschlagen";
        return false;
    }

    // --- Font-Resolution: Fallback-Kette (Kickoff-Entscheidung) ---
    const std::wstring want = to_wide(cfg.family.empty() ? "Cascadia Mono" : cfg.family);
    const std::wstring chain[] = {want, L"Consolas", L"Courier New"};
    for (const std::wstring& name : chain) {
        UINT32 fam_index = 0;
        BOOL exists = FALSE;
        if (!(SUCCEEDED(coll_->FindFamilyName(name.c_str(), &fam_index, &exists)) && exists)) {
            log::info("font: '" + to_utf8(name) + "' nicht in der System-Collection — naechster Kettenglied");
            continue;
        }
        if (FAILED(coll_->GetFontFamily(fam_index, &family_)) || !family_) continue;
        // Tatsächlich aufgelösten Namen loggen (FindFamilyName kann ähnlich
        // treffen) — Kickoff-Anforderung "tatsächlich aufgelöste Familie".
        IDWriteLocalizedStrings* names = nullptr;
        if (SUCCEEDED(family_->GetFamilyNames(&names)) && names) {
            UINT32 li = 0;
            BOOL li_exists = FALSE;
            if (SUCCEEDED(names->FindLocaleName(L"en-us", &li, &li_exists)) && li_exists) {
                UINT32 len = 0;
                names->GetStringLength(li, &len);
                std::wstring resolved(len + 1, L'\0');
                names->GetString(li, resolved.data(), len + 1); // mingw: 3-Arg-Variante
                resolved.resize(len);
                metrics_.resolved_family = resolved;
            }
            names->Release();
        }
        if (metrics_.resolved_family.empty()) metrics_.resolved_family = name;
        metrics_.fallback_used = (name != want);
        log::info("font: gewuenscht '" + to_utf8(want) + "' → aufgelöst '" +
                  to_utf8(metrics_.resolved_family) + "'" +
                  (metrics_.fallback_used ? " (FALLBACK — Config-Familie fehlt)" : ""));
        break;
    }
    if (!family_) {
        if (error) *error = "keine Family aus der Kette gefunden (Cascadia Mono/Consolas/Courier New)";
        return false;
    }

    // --- Faces: normal/bold/italic/bold-italic der aufgelösten Familie ---
    const DWRITE_FONT_WEIGHT weights[4] = {DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_WEIGHT_BOLD,
                                           DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_WEIGHT_BOLD};
    const DWRITE_FONT_STYLE styles[4] = {DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STYLE_OBLIQUE, DWRITE_FONT_STYLE_OBLIQUE};
    for (int s = 0; s < 4; ++s) {
        IDWriteFont* font = nullptr;
        if (SUCCEEDED(family_->GetFirstMatchingFont(weights[s], DWRITE_FONT_STRETCH_NORMAL,
                                                    styles[s], &font)) && font) {
            font->CreateFontFace(&faces_[s]);
            font->Release();
        }
        if (!faces_[s]) {
            if (s == NORMAL) {
                if (error) *error = "normal font face fehlgeschlagen";
                return false;
            }
            log::warn("font: face style " + std::to_string(s) + " fehlgeschlagen — normal wird wiederverwendet");
            faces_[s] = faces_[NORMAL];
            faces_[NORMAL]->AddRef();
        }
    }

    // --- Zellmaß aus DWRITE_FONT_METRICS (Kickoff: ins Log) ---
    DWRITE_FONT_METRICS fm{};
    faces_[NORMAL]->GetMetrics(&fm);
    UINT32 dpi = cfg.dpi ? cfg.dpi : GetDpiForSystem();
    if (dpi == 0) dpi = 96;
    em_px_ = cfg.size_pt * dpi / 72.0f;
    metrics_.em_px = em_px_;
    const float scale = em_px_ / static_cast<float>(fm.designUnitsPerEm);

    // Monospace-Check: Advance von 'A' vs. 'w' (Mono → identisch).
    const UINT32 cps[2] = {static_cast<uint32_t>(L'A'), static_cast<uint32_t>(L'w')};
    UINT16 gi[2] = {0, 0};
    faces_[NORMAL]->GetGlyphIndices(cps, 2, gi);
    float adv[2] = {0, 0};
    for (int k = 0; k < 2; ++k) {
        if (!gi[k]) continue;
        DWRITE_GLYPH_METRICS gm{};
        if (SUCCEEDED(faces_[NORMAL]->GetDesignGlyphMetrics(&gi[k], 1, &gm, FALSE)))
            adv[k] = gm.advanceWidth * scale;
    }
    const float advance = std::max(adv[0], adv[1]);
    if (adv[0] > 0 && std::fabs(adv[0] - adv[1]) > 0.5f)
        log::warn("font: MONOSPACE-Verdacht — Advance 'A'=" + std::to_string(adv[0]) +
                  "px != 'w'=" + std::to_string(adv[1]) + "px; benutze max()");

    const float line_spacing = (fm.ascent + fm.descent + fm.lineGap) * scale;
    metrics_.cell_w = std::max(1, static_cast<int>(std::ceil(advance)));
    metrics_.cell_h = std::max(8, static_cast<int>(std::ceil(line_spacing)));
    metrics_.baseline = static_cast<int>(std::lround(fm.ascent * scale));
    // Niemand soll angeschnitten werden: Zelle mind. baseline+descent hoch.
    const int need_h = metrics_.baseline + static_cast<int>(std::ceil(fm.descent * scale));
    if (need_h > metrics_.cell_h) {
        log::info("font: zellenhöhe " + std::to_string(metrics_.cell_h) + " → " +
                  std::to_string(need_h) + " px (descent-Schutz)");
        metrics_.cell_h = need_h;
    }
    log::info("font-metrics: dpi=" + std::to_string(dpi) + " em=" + std::to_string(em_px_) +
              "px designUnitsPerEm=" + std::to_string(fm.designUnitsPerEm) +
              " advance A=" + std::to_string(adv[0]) + " w=" + std::to_string(adv[1]) +
              " | zelle " + std::to_string(metrics_.cell_w) + "x" + std::to_string(metrics_.cell_h) +
              " px, baseline " + std::to_string(metrics_.baseline) +
              " px, lineSpacing " + std::to_string(line_spacing) + "px" +
              " (ascent " + std::to_string(fm.ascent) + " descent " + std::to_string(fm.descent) +
              " lineGap " + std::to_string(fm.lineGap) + " design-units)");
    ligatures_ = cfg.ligatures;
    log::info("font-ligatures: " + std::string(cfg.ligatures ? "an (Run-Shaping aktiv)" : "aus"));

    // --- Render-Mode + Atlas-Texturtyp (Testrunde 7 / Gemini 1a+1b):
    // CreateGlyphRunAnalysis lehnt DWRITE_RENDERING_MODE_DEFAULT ab (→ immer
    // E_INVALIDARG). Konkreten Mode ermitteln + passende Textur wählen. ---
    DWRITE_RENDERING_MODE rec = DWRITE_RENDERING_MODE_DEFAULT;
    IDWriteRenderingParams* rparams = nullptr;
    factory_->CreateRenderingParams(&rparams);
    const HRESULT rhr = faces_[NORMAL]->GetRecommendedRenderingMode(
        em_px_, 1.0f, DWRITE_MEASURING_MODE_NATURAL, rparams, &rec);
    if (rparams) rparams->Release();
    if (FAILED(rhr) || rec == DWRITE_RENDERING_MODE_DEFAULT) {
        if (FAILED(rhr))
            log::warn("dwrite: GetRecommendedRenderingMode " + hr_str(rhr) + " — NATURAL_SYMMETRIC");
        rec = DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC;
    }
    rendering_mode_ = rec;
    texture_type_ = (rec == DWRITE_RENDERING_MODE_ALIASED) ? DWRITE_TEXTURE_ALIASED_1x1
                                                           : DWRITE_TEXTURE_CLEARTYPE_3x1;
    log::info("dwrite: rendering mode " + std::string(rendering_mode_str(rec)) + " → Atlas-Textur " +
              (texture_type_ == DWRITE_TEXTURE_CLEARTYPE_3x1 ? "CLEARTYPE_3x1 (3 B/Pixel)"
                                                             : "ALIASED_1x1 (1 B/Pixel)"));

    // --- IDWriteFontFallback (Testrunde 7 / Gemini 5): liegt nicht per QI an
    // der Factory, sondern über IDWriteFactory2::GetSystemFontFallback
    // (dwrite_2.h, Windows 8.1+). Scheitert das → kuratierte Liste + Scan. ---
    if (SUCCEEDED(factory_->QueryInterface(IID_IDWriteFactory2_M, reinterpret_cast<void**>(&factory2_))) && factory2_) {
        if (SUCCEEDED(factory2_->GetSystemFontFallback(&fb_)) && fb_)
            log::info("font-fallback: IDWriteFontFallback via IDWriteFactory2::GetSystemFontFallback");
        else
            log::info("font-fallback: GetSystemFontFallback fehlgeschlagen — kuratierte Liste + Collection-Scan");
    } else {
        log::info("font-fallback: IDWriteFactory2 nicht verfuegbar — kuratierte Liste + Collection-Scan");
    }
    factory_->CreateTextAnalyzer(&analyzer_);

    // --- Atlas ---
    if (!create_atlas(1024, 1024)) {
        if (error) *error = "Glyphen-Atlas-Textur fehlgeschlagen";
        return false;
    }
    entries_.reserve(512);
    return true;
}

bool Text::create_atlas(int w, int h) {
    if (atlas_srv_) { atlas_srv_->Release(); atlas_srv_ = nullptr; }
    if (atlas_) { atlas_->Release(); atlas_ = nullptr; }

    // Testrunde 1 (Log 9648): "Atlas-Textur fehlgeschlagen" ohne Schritt-Angabe
    // → jeder D3D11-Schritt loggt jetzt Name + HRESULT einzeln.
    D3D11_TEXTURE2D_DESC td{};
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc = {1, 0};
    // Testrunde 2/3 (Probe v2 auf Andreas' System): USAGE_DEFAULT wirft bei
    // JEDEM Map-Typ E_INVALIDARG (auch WRITE), WARP ebenso — USAGE_DYNAMIC
    // + SRV-Bind ist der einzige Combo, der WRITE_DISCARD durchlässt
    // (fachlich auch der "korrekte" Ort für CPU-Write/GPU-Read).
    td.Usage = D3D11_USAGE_DYNAMIC;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    HRESULT hr = device_->CreateTexture2D(&td, nullptr, &atlas_);
    if (FAILED(hr)) {
        log::error("glyph-atlas: CreateTexture2D " + std::to_string(w) + "x" + std::to_string(h) +
                   " BGRA8/DYNAMIC/SRV/CPU-WRITE fehlgeschlagen: " + hr_str(hr) +
                   " (device=" + (device_ ? "ok" : "NULL") + ")");
        return false;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC svd{};
    svd.Format = td.Format;
    svd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    svd.Texture2D.MipLevels = 1;
    hr = device_->CreateShaderResourceView(atlas_, &svd, &atlas_srv_);
    if (FAILED(hr)) {
        log::error("glyph-atlas: CreateShaderResourceView fehlgeschlagen: " + hr_str(hr));
        return false;
    }

    if (!ctx_) {
        log::error("glyph-atlas: kein Device-Context (GetImmediateContext fehlgeschlagen)");
        return false;
    }

    // Testrunde 7 (Gemini 2): KEIN persistentes Map mehr — der CPU-Shadow ist
    // die wahre Quelle; flush_atlas() lädt ihn bei Bedarf in die Textur
    // (Map WRITE_DISCARD → Zeilenkopie → Unmap). Eine dauerhaft gemappte
    // Textur samplet der PS sonst mit Alpha 0 (alles transparent).
    atlas_cpu_.assign(static_cast<size_t>(w) * h * 4, 0);
    atlas_cpu_stride_ = w * 4;
    // Weißes Texel bei (0,0): Solid-Quads (Hintergrund, Cursor, Unterstrich)
    // samplen diese Stelle → Texel-Alpha 1 = deckende Farbe.
    reinterpret_cast<uint32_t*>(atlas_cpu_.data())[0] = 0xFFFFFFFFu;
    atlas_dirty_ = true;

    atlas_w_ = w;
    atlas_h_ = h;
    cursor_x_ = 1;
    cursor_y_ = 1;
    row_h_ = 0;
    log::info("glyph-atlas: " + std::to_string(w) + "x" + std::to_string(h) +
              " BGRA8 DYNAMIC (CPU-Shadow " + std::to_string((size_t)w * h * 4 / (1024 * 1024)) +
              " MB; Upload+Unmap bei flush_atlas)");
    return true;
}

// Testrunde 7 (Gemini 2): CPU-Shadow → Atlas-Textur (Map WRITE_DISCARD,
// zeilenweiser Copy unter Beachtung von RowPitch, Unmap). No-op ohne
// Änderungen. Aufrufer: GridRenderer::flush VOR dem Binden/Zeichnen.
bool Text::flush_atlas() {
    if (!atlas_ || !ctx_ || !atlas_dirty_) return true;
    D3D11_MAPPED_SUBRESOURCE ms{};
    const HRESULT hr = ctx_->Map(atlas_, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    if (FAILED(hr)) {
        log::error("glyph-atlas: Map(WRITE_DISCARD) im Flush fehlgeschlagen: " + hr_str(hr));
        return false;
    }
    const int bytes = atlas_w_ * 4;
    uint8_t* dst = static_cast<uint8_t*>(ms.pData);
    const uint8_t* src = atlas_cpu_.data();
    for (int j = 0; j < atlas_h_; ++j)
        std::memcpy(dst + (size_t)j * ms.RowPitch, src + (size_t)j * atlas_cpu_stride_, bytes);
    ctx_->Unmap(atlas_, 0);
    atlas_dirty_ = false;
    if (!atlas_upload_logged_) {
        atlas_upload_logged_ = true;
        log::info("glyph-atlas: CPU-Shadow → Textur hochgeladen + Unmap (GPU kann samplen)");
    }
    return true;
}

// Alle bereits gecachten Glyphen neu packen (nach Atlas-Wachstum). Ein
        // Glyph, der auch in der doppelt so großen Atlas-Fläche nicht passt,
        // wird von pack_glyph verworfen (Cap-Log).
void Text::rebuild_atlas() {
    for (auto& e : entries_) {
        if (!e.face) continue;
        pack_glyph(e, e.face, static_cast<Style>(e.style));
    }
    for (auto& ce : cluster_entries_) {
        pack_cluster(ce);
    }
}

void Text::reset_atlas() {
    for (auto& e : entries_) e.face = nullptr;
    entries_.clear();
    cache_.clear();
    cluster_entries_.clear();
    cluster_cache_.clear();
    for (int s = 0; s < 4; ++s)
        for (int c = 0; c < 128; ++c)
            ascii_cache_[s][c] = -1;
    if (!atlas_cpu_.empty()) {
        std::fill(atlas_cpu_.begin(), atlas_cpu_.end(), (uint8_t)0);
        reinterpret_cast<uint32_t*>(atlas_cpu_.data())[0] = 0xFFFFFFFFu;
    }
    cursor_x_ = 1;
    cursor_y_ = 1;
    row_h_ = 0;
    atlas_dirty_ = true;
    ++atlas_generation_;
    log::info("glyph-atlas: voll (" + std::to_string(atlas_w_) + "x" +
              std::to_string(atlas_h_) + ") — Eviction/Reset (gen=" +
              std::to_string(atlas_generation_) + ")");
}

bool Text::alloc_atlas_rect(int w, int h, int& out_x, int& out_y) {
    if (cursor_x_ + w + 1 > atlas_w_) {
        cursor_x_ = 1;
        cursor_y_ += row_h_ + 1;
        row_h_ = 0;
    }
    if (cursor_y_ + h + 1 > atlas_h_) {
        if (atlas_w_ < kAtlasMax) {
            const int nw = atlas_w_ * 2;
            if (!create_atlas(nw, nw)) return false;
            rebuild_atlas();
            ++atlas_generation_;
        } else {
            reset_atlas();
            if (w + 2 > atlas_w_ || h + 2 > atlas_h_) return false;
        }
        if (cursor_x_ + w + 1 > atlas_w_) {
            cursor_x_ = 1;
            cursor_y_ += row_h_ + 1;
            row_h_ = 0;
        }
    }
    out_x = cursor_x_;
    out_y = cursor_y_;
    row_h_ = std::max(row_h_, h);
    cursor_x_ += w + 1;
    return true;
}

bool Text::pack_glyph_run(Glyph& out, const DWRITE_GLYPH_RUN& run) {
    const UINT bpp = (texture_type_ == DWRITE_TEXTURE_CLEARTYPE_3x1) ? 3u : 1u;

    // 1) Farb-Emoji-Pfad (COLR/CPAL über IDWriteFactory2::TranslateColorGlyphRun).
    if (factory2_) {
        IDWriteColorGlyphRunEnumerator* col_enum = nullptr;
        const HRESULT chr = factory2_->TranslateColorGlyphRun(
            0.0f, static_cast<float>(metrics_.baseline), &run, nullptr,
            DWRITE_MEASURING_MODE_NATURAL, nullptr, 0, &col_enum);
        if (SUCCEEDED(chr) && col_enum) {
            struct Layer {
                RECT bounds{};
                std::vector<uint8_t> alpha;
                float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
            };
            std::vector<Layer> layers;
            BOOL has_run = FALSE;
            int min_l = 0, min_t = 0, max_r = 0, max_b = 0;
            bool first = true;

            while (SUCCEEDED(col_enum->MoveNext(&has_run)) && has_run) {
                const DWRITE_COLOR_GLYPH_RUN* cgr = nullptr;
                if (FAILED(col_enum->GetCurrentRun(&cgr)) || !cgr) continue;
                IDWriteGlyphRunAnalysis* an = nullptr;
                if (FAILED(factory_->CreateGlyphRunAnalysis(
                        &cgr->glyphRun, 1.0f, nullptr, rendering_mode_,
                        DWRITE_MEASURING_MODE_NATURAL, cgr->baselineOriginX,
                        cgr->baselineOriginY, &an)) || !an) continue;
                RECT bnd{};
                if (FAILED(an->GetAlphaTextureBounds(texture_type_, &bnd))) {
                    an->Release();
                    continue;
                }
                const int lw = bnd.right - bnd.left;
                const int lh = bnd.bottom - bnd.top;
                if (lw <= 0 || lh <= 0) {
                    an->Release();
                    continue;
                }
                Layer lay;
                lay.bounds = bnd;
                lay.alpha.resize(static_cast<size_t>(lw) * lh);
                std::vector<uint8_t> raw(static_cast<size_t>(lw) * lh * bpp);
                const HRESULT ahr = an->CreateAlphaTexture(texture_type_, &bnd, raw.data(), (UINT32)raw.size());
                an->Release();
                if (FAILED(ahr)) continue;
                for (size_t k = 0; k < static_cast<size_t>(lw) * lh; ++k) {
                    lay.alpha[k] = (bpp == 3)
                        ? static_cast<uint8_t>((raw[k * 3] + raw[k * 3 + 1] + raw[k * 3 + 2] + 1) / 3)
                        : raw[k];
                }
                if (cgr->paletteIndex != 0xFFFF) {
                    lay.r = cgr->runColor.r;
                    lay.g = cgr->runColor.g;
                    lay.b = cgr->runColor.b;
                    lay.a = cgr->runColor.a;
                }
                if (first) {
                    min_l = bnd.left; min_t = bnd.top; max_r = bnd.right; max_b = bnd.bottom;
                    first = false;
                } else {
                    min_l = std::min<int>(min_l, bnd.left);
                    min_t = std::min<int>(min_t, bnd.top);
                    max_r = std::max<int>(max_r, bnd.right);
                    max_b = std::max<int>(max_b, bnd.bottom);
                }
                layers.push_back(std::move(lay));
            }
            col_enum->Release();

            if (!layers.empty()) {
                const int w = max_r - min_l;
                const int h = max_b - min_t;
                int ax = 0, ay = 0;
                if (!alloc_atlas_rect(w, h, ax, ay)) return false;

                const int dst_stride = atlas_cpu_stride_ / 4;
                uint32_t* dst = reinterpret_cast<uint32_t*>(atlas_cpu_.data()) +
                                (size_t)ay * dst_stride + ax;
                std::vector<float> buf(static_cast<size_t>(w) * h * 4, 0.0f);
                for (const auto& lay : layers) {
                    const int lw = lay.bounds.right - lay.bounds.left;
                    const int lh = lay.bounds.bottom - lay.bounds.top;
                    const int ox = lay.bounds.left - min_l;
                    const int oy = lay.bounds.top - min_t;
                    for (int j = 0; j < lh; ++j) {
                        for (int i = 0; i < lw; ++i) {
                            const float sa = (lay.alpha[(size_t)j * lw + i] / 255.0f) * lay.a;
                            if (sa <= 0.0f) continue;
                            const size_t di = ((size_t)(oy + j) * w + (ox + i)) * 4;
                            const float inv = 1.0f - sa;
                            buf[di + 0] = lay.b * sa + buf[di + 0] * inv;
                            buf[di + 1] = lay.g * sa + buf[di + 1] * inv;
                            buf[di + 2] = lay.r * sa + buf[di + 2] * inv;
                            buf[di + 3] = sa + buf[di + 3] * inv;
                        }
                    }
                }
                for (int j = 0; j < h; ++j) {
                    uint32_t* row_dst = dst + (size_t)j * dst_stride;
                    for (int i = 0; i < w; ++i) {
                        const size_t si = ((size_t)j * w + i) * 4;
                        const uint32_t cb = static_cast<uint32_t>(std::clamp(buf[si + 0] * 255.0f + 0.5f, 0.0f, 255.0f));
                        const uint32_t cg = static_cast<uint32_t>(std::clamp(buf[si + 1] * 255.0f + 0.5f, 0.0f, 255.0f));
                        const uint32_t cr = static_cast<uint32_t>(std::clamp(buf[si + 2] * 255.0f + 0.5f, 0.0f, 255.0f));
                        const uint32_t ca = static_cast<uint32_t>(std::clamp(buf[si + 3] * 255.0f + 0.5f, 0.0f, 255.0f));
                        row_dst[i] = (ca << 24) | (cr << 16) | (cg << 8) | cb;
                    }
                }
                atlas_dirty_ = true;
                out.x = ax; out.y = ay; out.w = w; out.h = h;
                out.dx = min_l; out.dy = min_t;
                out.color = true;
                return true;
            }
        }
        if (col_enum) col_enum->Release();
    }

    // 2) Monochrom-Pfad: premultiplied Weiß (a, a, a, a) im BGRA8-Atlas.
    IDWriteGlyphRunAnalysis* analysis = nullptr;
    if (FAILED(factory_->CreateGlyphRunAnalysis(&run, 1.0f, nullptr, rendering_mode_,
                                                DWRITE_MEASURING_MODE_NATURAL, 0,
                                                static_cast<float>(metrics_.baseline), &analysis)) || !analysis) {
        return false;
    }
    RECT bounds{};
    if (FAILED(analysis->GetAlphaTextureBounds(texture_type_, &bounds))) {
        analysis->Release();
        return false;
    }
    const int w = bounds.right - bounds.left;
    const int h = bounds.bottom - bounds.top;
    if (w <= 0 || h <= 0) {
        out = {};
        out.dx = bounds.left;
        out.dy = bounds.top;
        analysis->Release();
        return true;
    }

    std::vector<uint8_t> raw(static_cast<size_t>(w) * h * bpp);
    const HRESULT hr = analysis->CreateAlphaTexture(texture_type_, &bounds,
                                                    raw.data(), (UINT32)raw.size());
    analysis->Release();
    if (FAILED(hr)) return false;

    int ax = 0, ay = 0;
    if (!alloc_atlas_rect(w, h, ax, ay)) return false;

    const int dst_stride = atlas_cpu_stride_ / 4;
    uint32_t* dst = reinterpret_cast<uint32_t*>(atlas_cpu_.data()) +
                    (size_t)ay * dst_stride + ax;
    for (int j = 0; j < h; ++j) {
        uint32_t* row_dst = dst + (size_t)j * dst_stride;
        const uint8_t* row_src = raw.data() + (size_t)j * w * bpp;
        for (int i = 0; i < w; ++i) {
            const uint32_t a = (bpp == 3)
                ? static_cast<uint32_t>((row_src[i * 3] + row_src[i * 3 + 1] + row_src[i * 3 + 2] + 1) / 3)
                : static_cast<uint32_t>(row_src[i]);
            row_dst[i] = (a << 24) | (a << 16) | (a << 8) | a;
        }
    }
    atlas_dirty_ = true;
    out.x = ax; out.y = ay; out.w = w; out.h = h;
    out.dx = bounds.left; out.dy = bounds.top;
    out.color = false;
    return true;
}

bool Text::pack_glyph(CacheEntry& e, IDWriteFontFace* face, Style style) {
    const bool quiet = fail_logged_ >= 6;
    const uint32_t cp = e.cp;
    UINT16 gi = 0;
    HRESULT ghr = face->GetGlyphIndices(&cp, 1, &gi);
    if (FAILED(ghr) || gi == 0) {
        if (!quiet) { log::trace("pack_glyph " + hex_cp(cp) + ": GetGlyphIndices " + hr_str(ghr) + " gi=" + std::to_string(gi)); ++fail_logged_; }
        return false;
    }

    const UINT16 gi16 = gi;
    const FLOAT zero_adv = 0.0f;
    DWRITE_GLYPH_RUN run{};
    run.fontFace = face;
    run.fontEmSize = em_px_;
    run.glyphCount = 1;
    run.glyphIndices = &gi16;
    run.glyphAdvances = &zero_adv;
    e.face = face;
    e.style = static_cast<uint8_t>(style);
    return pack_glyph_run(e.glyph, run);
}

IDWriteFontFace* Text::fallback_face(uint32_t cp) {
    auto it = fb_cache_.find(cp);
    if (it != fb_cache_.end()) return it->second;

    IDWriteFontFace* found = nullptr;
    char how[128] = {};

    // 1) IDWriteFontFallback (System-Fallback via IDWriteFactory2, falls in
    // init() bezogen). Außerhalb des BMP (Emoji) als Surrogate-Paar.
    if (fb_ && faces_[NORMAL]) {
        WCHAR cp16[2];
        UINT32 count = 1;
        if (cp > 0xFFFF) {
            const UINT32 v = cp - 0x10000;
            cp16[0] = static_cast<WCHAR>(0xD800 + (v >> 10));
            cp16[1] = static_cast<WCHAR>(0xDC00 + (v & 0x3FF));
            count = 2;
        } else {
            cp16[0] = static_cast<WCHAR>(cp);
        }
        AnalysisSource src(cp16, count);
        IDWriteFont* mapped = nullptr;
        UINT32 mapped_len = 0;
        FLOAT scale = 1.0f;
        const std::wstring base_fam = metrics_.resolved_family;
        const HRESULT hr = fb_->MapCharacters(&src, 0, count, coll_, base_fam.c_str(),
                                              DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL,
                                              &mapped_len, &mapped, &scale);
        if (SUCCEEDED(hr) && mapped) {
            IDWriteFontFace* f = nullptr;
            if (SUCCEEDED(mapped->CreateFontFace(&f)) && f) {
                UINT16 gi = 0;
                if (SUCCEEDED(f->GetGlyphIndices(&cp, 1, &gi)) && gi != 0) {
                    found = f;
                    std::snprintf(how, sizeof(how), "IDWriteFontFallback (scale %.2f)", scale);
                } else {
                    f->Release(); // zugeordnete Family kennt den Glyphen doch nicht
                }
            }
            mapped->Release();
        } else {
            log::trace("font-fallback: MapCharacters " + hex_cp(cp) + " " + hr_str(hr));
        }
    }

    // 2) Kuratierte Liste (Emoji/Symbol/CJK) — deterministisch vor Scan.
    if (!found) {
        for (int i = 0; i < kFallbackFamilyCount && !found; ++i) {
            UINT32 idx = 0;
            BOOL exists = FALSE;
            if (!(SUCCEEDED(coll_->FindFamilyName(kFallbackFamilies[i], &idx, &exists)) && exists))
                continue;
            IDWriteFontFamily* fam = nullptr;
            if (FAILED(coll_->GetFontFamily(idx, &fam)) || !fam) continue;
            IDWriteFont* font = nullptr;
            if (SUCCEEDED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL,
                                                    DWRITE_FONT_STRETCH_NORMAL,
                                                    DWRITE_FONT_STYLE_NORMAL, &font)) && font) {
                IDWriteFontFace* f = nullptr;
                if (SUCCEEDED(font->CreateFontFace(&f)) && f) {
                    UINT16 gi = 0;
                    if (SUCCEEDED(f->GetGlyphIndices(&cp, 1, &gi)) && gi != 0) {
                        found = f;
                        std::snprintf(how, sizeof(how), "kuratierte Liste '%s'",
                                      to_utf8(kFallbackFamilies[i]).c_str());
                    } else {
                        f->Release();
                    }
                }
                font->Release();
            }
            fam->Release();
        }
    }

    // 3) Blind-Scan der System-Collection (gecappt).
    if (!found) {
        const UINT32 n = std::min(coll_->GetFontFamilyCount(), (UINT32)kScanCap);
        for (UINT32 i = 0; i < n && !found; ++i) {
            IDWriteFontFamily* fam = nullptr;
            if (FAILED(coll_->GetFontFamily(i, &fam)) || !fam) continue;
            IDWriteFont* font = nullptr;
            if (SUCCEEDED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL,
                                                    DWRITE_FONT_STRETCH_NORMAL,
                                                    DWRITE_FONT_STYLE_NORMAL, &font)) && font) {
                IDWriteFontFace* f = nullptr;
                if (SUCCEEDED(font->CreateFontFace(&f)) && f) {
                    UINT16 gi = 0;
                    if (SUCCEEDED(f->GetGlyphIndices(&cp, 1, &gi)) && gi != 0) {
                        found = f;
                        IDWriteLocalizedStrings* names = nullptr;
                        std::string fname = "?";
                        if (SUCCEEDED(fam->GetFamilyNames(&names)) && names) {
                            UINT32 len = 0;
                            names->GetStringLength(0, &len);
                            std::wstring w(len + 1, L'\0');
                            names->GetString(0, w.data(), len + 1); // mingw: 3-Arg
                            fname = to_utf8(w);
                            names->Release();
                        }
                        std::snprintf(how, sizeof(how), "Collection-Scan family[%u] '%s'", i, fname.c_str());
                    } else {
                        f->Release();
                    }
                }
                font->Release();
            }
            fam->Release();
        }
    }

    if (found) {
        owned_faces_.push_back(found);
        fb_cache_[cp] = found;
        log::trace("font-fallback: " + hex_cp(cp) + " via " + how);
    } else {
        fb_cache_[cp] = nullptr;
    }
    return found;
}

const Glyph* Text::glyph(uint32_t cp, bool bold, bool italic) {
    if (!factory_ || cp == 0) return nullptr;
    const Style style = static_cast<Style>((bold ? 1 : 0) | (italic ? 2 : 0));
    if (cp < 128) {
        const int idx = ascii_cache_[style][cp];
        if (idx >= 0) return &entries_[(size_t)idx].glyph;
    }
    const uint64_t key = (static_cast<uint64_t>(cp) << 2) | style;

    auto cit = cache_.find(key);
    if (cit != cache_.end()) return &entries_[cit->second].glyph;

    CacheEntry e;
    e.cp = cp;
    e.style = static_cast<uint8_t>(style);
    IDWriteFontFace* face = faces_[style];
    if (!face || !pack_glyph(e, face, style)) {
        // Familien-Face kennt den Glyphen nicht → Fallback-Kette.
        IDWriteFontFace* fb = fallback_face(cp);
        if (!fb || !pack_glyph(e, fb, style)) {
            // Negative-Caching: leeren Sentinel ablegen, damit fehlende
            // Codepoints nicht in jedem Frame erneut gesucht werden.
            e.glyph = {};
            e.face = nullptr;
        }
    }

    const size_t idx = entries_.size();
    entries_.push_back(e);
    cache_[key] = idx;
    if (cp < 128) ascii_cache_[style][cp] = static_cast<int>(idx);
    return &entries_[idx].glyph;
}

bool Text::pack_cluster(ClusterEntry& e) {
    if (!analyzer_ || e.cps.empty()) return false;
    std::wstring u16;
    u16.reserve(e.cps.size() * 2);
    for (uint32_t cp : e.cps) {
        if (cp <= 0xFFFFu) {
            u16.push_back(static_cast<WCHAR>(cp));
        } else {
            const uint32_t v = cp - 0x10000u;
            u16.push_back(static_cast<WCHAR>(0xD800u + (v >> 10)));
            u16.push_back(static_cast<WCHAR>(0xDC00u + (v & 0x3FFu)));
        }
    }

    IDWriteFontFace* face = faces_[e.style];
    IDWriteFontFace* mapped_face = nullptr;
    if (!e.ligature && fb_) {
        AnalysisSource src(u16.c_str(), static_cast<UINT32>(u16.size()));
        IDWriteFont* mapped = nullptr;
        UINT32 mapped_len = 0;
        FLOAT scale = 1.0f;
        if (SUCCEEDED(fb_->MapCharacters(&src, 0, static_cast<UINT32>(u16.size()),
                                         coll_, metrics_.resolved_family.c_str(),
                                         DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, &mapped_len, &mapped, &scale)) &&
            mapped) {
            mapped->CreateFontFace(&mapped_face);
            mapped->Release();
            if (mapped_face) face = mapped_face;
        }
    }
    if (!e.ligature && !mapped_face) {
        UINT16 gi0 = 0;
        if (!face || FAILED(face->GetGlyphIndices(&e.cps[0], 1, &gi0)) || gi0 == 0) {
            if (IDWriteFontFace* fb = fallback_face(e.cps[0])) face = fb;
        }
    }
    if (!face) return false;

    const UINT32 tlen = static_cast<UINT32>(u16.size());
    const UINT32 max_g = 3u * tlen / 2u + 16u;
    std::vector<UINT16> cmap(tlen);
    std::vector<DWRITE_SHAPING_TEXT_PROPERTIES> tprops(tlen);
    std::vector<UINT16> gind(max_g);
    std::vector<DWRITE_SHAPING_GLYPH_PROPERTIES> gprops(max_g);
    UINT32 actual_g = 0;

    AnalysisSource script_src(u16.c_str(), tlen);
    ScriptSink script_sink;
    analyzer_->AnalyzeScript(&script_src, 0, tlen, &script_sink);
    DWRITE_SCRIPT_ANALYSIS sa = script_sink.sa;

    std::vector<UINT16> raw_gi;
    if (e.ligature) {
        raw_gi.resize(e.cps.size(), 0);
        face->GetGlyphIndices(e.cps.data(), static_cast<UINT32>(e.cps.size()), raw_gi.data());
    }

    const DWRITE_FONT_FEATURE liga_feats[2] = {
        {DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 1},
        {DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_ALTERNATES, 1},
    };
    DWRITE_TYPOGRAPHIC_FEATURES typo{const_cast<DWRITE_FONT_FEATURE*>(liga_feats), 2};
    const DWRITE_TYPOGRAPHIC_FEATURES* feat_ptr = &typo;
    const UINT32 feat_len = tlen;

    const HRESULT ghr = analyzer_->GetGlyphs(
        u16.c_str(), tlen, face, FALSE, FALSE, &sa, L"en-us", nullptr,
        e.ligature ? &feat_ptr : nullptr, e.ligature ? &feat_len : nullptr,
        e.ligature ? 1u : 0u, max_g, cmap.data(), tprops.data(),
        gind.data(), gprops.data(), &actual_g);
    if (FAILED(ghr) || actual_g == 0) {
        if (mapped_face) mapped_face->Release();
        return false;
    }
    if (e.ligature) {
        bool changed = (actual_g != e.cps.size());
        if (!changed) {
            for (size_t i = 0; i < actual_g; ++i) {
                if (gind[i] != raw_gi[i]) { changed = true; break; }
            }
        }
        if (!changed) {
            if (mapped_face) mapped_face->Release();
            return false; // Font hat keine Ligatur gebildet → Einzelglyphen nutzen
        }
    }

    std::vector<FLOAT> gadv(actual_g, 0.0f);
    std::vector<DWRITE_GLYPH_OFFSET> goff(actual_g);
    const HRESULT phr = analyzer_->GetGlyphPlacements(
        u16.c_str(), cmap.data(), tprops.data(), tlen,
        gind.data(), gprops.data(), actual_g, face, em_px_, FALSE, FALSE,
        &sa, L"en-us",
        e.ligature ? &feat_ptr : nullptr, e.ligature ? &feat_len : nullptr,
        e.ligature ? 1u : 0u, gadv.data(), goff.data());
    if (FAILED(phr)) {
        if (mapped_face) mapped_face->Release();
        return false;
    }

    DWRITE_GLYPH_RUN run{};
    run.fontFace = face;
    run.fontEmSize = em_px_;
    run.glyphCount = actual_g;
    run.glyphIndices = gind.data();
    run.glyphAdvances = gadv.data();
    run.glyphOffsets = goff.data();
    const bool ok = pack_glyph_run(e.glyph, run);
    if (mapped_face) mapped_face->Release();
    return ok;
}

const Glyph* Text::cluster_glyph(const uint32_t* cps, size_t count, bool bold, bool italic) {
    if (!factory_ || !cps || count == 0) return nullptr;
    if (count == 1) return glyph(cps[0], bold, italic);
    const Style style = static_cast<Style>((bold ? 1 : 0) | (italic ? 2 : 0));
    std::string key;
    key.push_back(static_cast<char>(style));
    key.push_back(0); // cluster
    key.append(reinterpret_cast<const char*>(cps), count * sizeof(uint32_t));
    auto it = cluster_cache_.find(key);
    if (it != cluster_cache_.end()) {
        const auto& ce = cluster_entries_[it->second];
        return ce.glyph.w > 0 ? &ce.glyph : nullptr;
    }
    ClusterEntry ce;
    ce.cps.assign(cps, cps + count);
    ce.style = static_cast<uint8_t>(style);
    ce.ligature = false;
    const bool ok = pack_cluster(ce);
    const size_t idx = cluster_entries_.size();
    cluster_entries_.push_back(std::move(ce));
    cluster_cache_[std::move(key)] = idx;
    return ok ? &cluster_entries_[idx].glyph : glyph(cps[0], bold, italic);
}

const Glyph* Text::ligature_glyph(const uint32_t* cps, size_t count, bool bold, bool italic) {
    if (!ligatures_ || !factory_ || !cps || count < 2) return nullptr;
    const Style style = static_cast<Style>((bold ? 1 : 0) | (italic ? 2 : 0));
    std::string key;
    key.push_back(static_cast<char>(style));
    key.push_back(1); // ligature
    key.append(reinterpret_cast<const char*>(cps), count * sizeof(uint32_t));
    auto it = cluster_cache_.find(key);
    if (it != cluster_cache_.end()) {
        const auto& ce = cluster_entries_[it->second];
        return ce.glyph.w > 0 ? &ce.glyph : nullptr;
    }
    ClusterEntry ce;
    ce.cps.assign(cps, cps + count);
    ce.style = static_cast<uint8_t>(style);
    ce.ligature = true;
    const bool ok = pack_cluster(ce);
    const size_t idx = cluster_entries_.size();
    cluster_entries_.push_back(std::move(ce));
    cluster_cache_[std::move(key)] = idx;
    return ok ? &cluster_entries_[idx].glyph : nullptr;
}

void Text::shutdown() {
    for (auto& e : entries_) e.face = nullptr; // References liegen in faces_/owned_faces_
    entries_.clear();
    cache_.clear();
    for (int s = 0; s < 4; ++s)
        for (int c = 0; c < 128; ++c)
            ascii_cache_[s][c] = -1;
    cluster_entries_.clear();
    cluster_cache_.clear();
    for (IDWriteFontFace* f : owned_faces_)
        if (f) f->Release();
    owned_faces_.clear();
    fb_cache_.clear();
    for (int s = 0; s < 4; ++s)
        if (faces_[s]) { faces_[s]->Release(); faces_[s] = nullptr; }
    if (fb_) { fb_->Release(); fb_ = nullptr; }
    if (analyzer_) { analyzer_->Release(); analyzer_ = nullptr; }
    if (family_) { family_->Release(); family_ = nullptr; }
    if (coll_) { coll_->Release(); coll_ = nullptr; }
    if (atlas_srv_) { atlas_srv_->Release(); atlas_srv_ = nullptr; }
    if (atlas_) { atlas_->Release(); atlas_ = nullptr; }
    if (ctx_) { ctx_->Release(); ctx_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    if (factory2_) { factory2_->Release(); factory2_ = nullptr; }
    if (factory_) { factory_->Release(); factory_ = nullptr; }
    metrics_ = {};
    atlas_upload_logged_ = false;
    fail_logged_ = 0;
    atlas_dirty_ = false;
    atlas_w_ = 0;
    atlas_h_ = 0;
    atlas_generation_ = 1;
    log::info("text: freigegeben (atlas/faces/factory)");
}

} // namespace winterm::render
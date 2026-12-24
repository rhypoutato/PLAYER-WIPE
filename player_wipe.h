#pragma once

#include <GLES3/gl3.h>
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

// Lightweight STB image loader (STB_IMAGE_IMPLEMENTATION is defined once in main.cpp)
#include "stb_image.h"

// Custom portrait & team crest folders (no 13-char limit!)
static constexpr const char* kPortraitDir    = "/sdcard/PatatasPortraits/";
static constexpr const char* kPortraitDirAlt = "/storage/emulated/0/PatatasPortraits/";
static constexpr const char* kLogoDir        = "/sdcard/PatatasPortraits/logos/";
static constexpr const char* kLogoDirAlt     = "/storage/emulated/0/PatatasPortraits/logos/";
inline char g_lastImgStatus[96] = "Img:IDLE";

enum WipeMode {
    WIPE_MODE_INTRO_AND_CARD = 0, // Team Crest -> Player Info card -> clear for Replay
    WIPE_MODE_OUTRO_CREST    = 1  // Team Crest outro -> clear for live game
};

struct WipeState {
    bool     active;
    WipeMode mode;
    double   start;
    double   duration;        // ~2.20s for Intro+Card, ~0.95s for Outro Crest
    char     firstName[32];   // e.g. "JAYSON"
    char     lastName[32];    // e.g. "TATUM"
    char     teamName[48];    // e.g. "BOSTON CELTICS"
    char     posNum[24];      // e.g. "SF | #0"
    int      pts;
    int      reb;
    int      ast;
    char     portraitKey[64]; // /sdcard/PatatasPortraits/<key>.png
    char     logoKey[32];     // /sdcard/PatatasPortraits/logos/<key>.png
    ImU32    accentColor;     // Team RGB accent color (alpha applied dynamically)
};

inline WipeState g_wipe = {
    false, WIPE_MODE_INTRO_AND_CARD, 0.0, 2.20, "", "", "", "", 0, 0, 0, "", "", IM_COL32(0, 230, 118, 255)
};

struct CachedTexture {
    GLuint id    = 0;
    int    w     = 0;
    int    h     = 0;
    bool   tried = false;
};

inline std::unordered_map<std::string, CachedTexture> g_texCache;

inline void Wipe_ClearTexCache() {
    for (auto& kv : g_texCache) {
        if (kv.second.id != 0) {
            glDeleteTextures(1, &kv.second.id);
        }
    }
    g_texCache.clear();
}

inline CachedTexture Wipe_GetTexture(const char* dir, const char* key, const char* tag) {
    if (!dir || !key || key[0] == '\0') return {};

    std::string safe;
    for (const char* p = key; *p; ++p) {
        char c = *p;
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            safe.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    if (safe.empty()) return {};

    std::string cacheKey = std::string(tag) + ":" + safe;
    auto it = g_texCache.find(cacheKey);
    if (it != g_texCache.end()) return it->second;

    CachedTexture tex{};
    tex.tried = true;

    // Keep VRAM footprint tiny on low-end devices
    if (g_texCache.size() >= 24) {
        Wipe_ClearTexCache();
    }

    char path[256];
    std::snprintf(path, sizeof(path), "%s%s.png", dir, safe.c_str());

    int w = 0, h = 0, ch = 0;
    unsigned char* pixels = stbi_load(path, &w, &h, &ch, 4);
    if (!pixels && std::strcmp(tag, "port") == 0) {
        std::snprintf(path, sizeof(path), "%s%s.png", kPortraitDirAlt, safe.c_str());
        pixels = stbi_load(path, &w, &h, &ch, 4);
    } else if (!pixels && std::strcmp(tag, "logo") == 0) {
        std::snprintf(path, sizeof(path), "%s%s.png", kLogoDirAlt, safe.c_str());
        pixels = stbi_load(path, &w, &h, &ch, 4);
    }
    if (std::strcmp(tag, "port") == 0) {
        if (!pixels) {
            std::snprintf(g_lastImgStatus, sizeof(g_lastImgStatus), "Img:MISS %s.png", safe.c_str());
        } else if (w <= 0 || h <= 0 || w > 4096 || h > 4096) {
            std::snprintf(g_lastImgStatus, sizeof(g_lastImgStatus), "Img:BIG %dx%d", w, h);
        } else {
            std::snprintf(g_lastImgStatus, sizeof(g_lastImgStatus), "Img:OK %dx%d", w, h);
        }
    }
    if (pixels && w > 0 && h > 0 && w <= 4096 && h <= 4096) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindTexture(GL_TEXTURE_2D, 0);

        tex.id = id;
        tex.w  = w;
        tex.h  = h;
    }
    if (pixels) stbi_image_free(pixels);

    g_texCache[cacheKey] = tex;
    return tex;
}

inline void Wipe_Trigger(
    WipeMode mode,
    const char* firstName,
    const char* lastName,
    const char* teamName,
    const char* posNum,
    int pts,
    int reb,
    int ast,
    const char* portraitKey,
    const char* logoKey,
    ImU32 accentRgb = IM_COL32(0, 230, 118, 255),
    double duration = 2.20
) {
    auto copyStr = [](char* dst, size_t n, const char* src) {
        std::strncpy(dst, src ? src : "", n - 1);
        dst[n - 1] = '\0';
    };
    copyStr(g_wipe.firstName,   sizeof(g_wipe.firstName),   firstName);
    copyStr(g_wipe.lastName,    sizeof(g_wipe.lastName),    lastName);
    copyStr(g_wipe.teamName,    sizeof(g_wipe.teamName),    teamName);
    copyStr(g_wipe.posNum,      sizeof(g_wipe.posNum),      posNum);
    copyStr(g_wipe.portraitKey, sizeof(g_wipe.portraitKey), portraitKey);
    copyStr(g_wipe.logoKey,     sizeof(g_wipe.logoKey),     logoKey);

    g_wipe.mode        = mode;
    g_wipe.pts         = pts;
    g_wipe.reb         = reb;
    g_wipe.ast         = ast;
    g_wipe.accentColor = accentRgb;
    g_wipe.duration    = std::max(0.60, duration);
    g_wipe.start       = ImGui::GetTime();
    g_wipe.active      = true;
}

inline bool Wipe_IsActive(double now) {
    if (!g_wipe.active) return false;
    double elapsed = now - g_wipe.start;
    if (elapsed < 0.0 || elapsed > g_wipe.duration) {
        g_wipe.active = false;
        return false;
    }
    return true;
}

namespace wipe_detail {

inline ImU32 WithAlpha(ImU32 rgb, float alpha) {
    int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    return (rgb & 0x00FFFFFFu) | (static_cast<ImU32>(a) << 24);
}

inline ImU32 Darken(ImU32 rgb, float factor, float alpha) {
    int r = static_cast<int>(((rgb)       & 0xFF) * factor);
    int g = static_cast<int>(((rgb >> 8)  & 0xFF) * factor);
    int b = static_cast<int>(((rgb >> 16) & 0xFF) * factor);
    int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255), a);
}

inline float EaseOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

inline float EaseInCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t;
}

inline void DrawSlantedBar(ImDrawList* dl, float xLeft, float width, float height, float slant, ImU32 col) {
    dl->AddQuadFilled(
        ImVec2(xLeft + slant, 0.0f),
        ImVec2(xLeft + width + slant, 0.0f),
        ImVec2(xLeft + width, height),
        ImVec2(xLeft, height),
        col
    );
}

inline void DrawTextShadow(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, float alpha, const char* text) {
    if (!text || text[0] == '\0') return;
    dl->AddText(font, size, ImVec2(pos.x + 2.5f, pos.y + 2.5f), WithAlpha(IM_COL32(0, 0, 0, 255), alpha * 0.65f), text);
    dl->AddText(font, size, pos, WithAlpha(col, alpha), text);
}

// Fully opaque (1.0 alpha during hold) so nothing from the default wipe bleeds through
inline void DrawGradientBg(ImDrawList* dl, float sw, float sh, ImU32 accent, float alpha) {
    const ImU32 leftCol  = Darken(IM_COL32(10, 14, 18, 255), 1.0f, alpha);
    const ImU32 rightCol = Darken(accent, 0.44f, alpha);
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh), leftCol, rightCol, rightCol, leftCol);
}

inline void DrawLogoWatermark(ImDrawList* dl, const CachedTexture& logo, float cx, float cy, float size, float alpha) {
    if (logo.id == 0) return;
    float aspect = static_cast<float>(logo.w) / static_cast<float>(logo.h);
    float w = size * aspect;
    float h = size;
    dl->AddImage(
        (ImTextureID)(uintptr_t)(logo.id),
        ImVec2(cx - w * 0.5f, cy - h * 0.5f),
        ImVec2(cx + w * 0.5f, cy + h * 0.5f),
        ImVec2(0, 0), ImVec2(1, 1),
        WithAlpha(IM_COL32(255, 255, 255, 255), alpha)
    );
}

inline void DrawTeamCrestScene(
    ImDrawList* dl, ImFont* font, const CachedTexture& logo,
    float sw, float sh, float scale, float slant,
    ImU32 accent, const char* teamName, float p, float alpha
) {
    const float pop = EaseOutCubic(std::clamp(p / 0.45f, 0.0f, 1.0f));
    const float stripeX = sw * 0.50f + (p - 0.5f) * 44.0f * scale;

    DrawSlantedBar(dl, stripeX - slant * 0.5f, 38.0f * scale, sh, slant,
                   WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.14f));
    DrawSlantedBar(dl, stripeX - slant * 0.5f - 6.0f * scale, 5.0f * scale, sh, slant,
                   WithAlpha(accent, alpha * 0.85f));

    // Faint background crest watermark
    DrawLogoWatermark(dl, logo, sw * 0.5f, sh * 0.5f, sh * 0.88f, alpha * 0.12f);

    // Crisp centered crest
    const float crestSz = sh * (0.34f + 0.04f * pop);
    DrawLogoWatermark(dl, logo, sw * 0.5f, sh * 0.43f, crestSz, alpha);

    // Team name + thin accent underline
    const char* tName = (teamName && teamName[0]) ? teamName : "TEAM NAME";
    const float nameSize = 40.0f * scale;
    ImVec2 sz = font->CalcTextSizeA(nameSize, FLT_MAX, 0.0f, tName);
    const float tx = (sw - sz.x) * 0.5f;
    const float ty = sh * 0.70f;
    DrawTextShadow(dl, font, nameSize, ImVec2(tx, ty), IM_COL32(255, 255, 255, 255), alpha, tName);

    const float lineW = std::max(sz.x, 220.0f * scale) * pop;
    dl->AddRectFilled(
        ImVec2((sw - lineW) * 0.5f, ty + sz.y + 8.0f * scale),
        ImVec2((sw + lineW) * 0.5f, ty + sz.y + 13.0f * scale),
        WithAlpha(accent, alpha)
    );
}

} // namespace wipe_detail

// Exact 4-step broadcast flow:
//   Intro trigger: Team Crest -> Player Info card -> cleanly fades out for Replay Highlight
//   Outro trigger: Team Crest outro -> cleanly fades out for live game
inline void Wipe_Draw() {
    const double now = ImGui::GetTime();
    if (!Wipe_IsActive(now)) return;

    const float t  = static_cast<float>((now - g_wipe.start) / g_wipe.duration);
    ImGuiIO& io    = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font   = ImGui::GetFont();

    const float sw    = io.DisplaySize.x;
    const float sh    = io.DisplaySize.y;
    const float scale = std::clamp(sh / 720.0f, 0.70f, 2.0f);
    const float slant = 120.0f * scale;

    // Fast fade in (0..0.08) and smooth fade out (0.85..1.00)
    float masterA = 1.0f;
    if (t < 0.08f) masterA = wipe_detail::EaseOutCubic(t / 0.08f);
    else if (t > 0.85f) masterA = 1.0f - wipe_detail::EaseInCubic((t - 0.85f) / 0.15f);
    masterA = std::clamp(masterA, 0.0f, 1.0f);

    // Fully opaque background during hold so default wipe never shows through
    wipe_detail::DrawGradientBg(dl, sw, sh, g_wipe.accentColor, masterA);

    const CachedTexture logo     = Wipe_GetTexture(kLogoDir, g_wipe.logoKey, "logo");
    const CachedTexture portrait = Wipe_GetTexture(kPortraitDir, g_wipe.portraitKey, "port");

    // ---- OUTRO MODE: TEAM CREST ONLY ----
    if (g_wipe.mode == WIPE_MODE_OUTRO_CREST) {
        wipe_detail::DrawTeamCrestScene(dl, font, logo, sw, sh, scale, slant,
                                        g_wipe.accentColor, g_wipe.teamName, t, masterA);
        return;
    }

    // ---- INTRO MODE: PHASE 1 = TEAM CREST (0.00..0.32) ----
    if (t < 0.32f) {
        float p = t / 0.32f;
        wipe_detail::DrawTeamCrestScene(dl, font, logo, sw, sh, scale, slant,
                                        g_wipe.accentColor, g_wipe.teamName, p, masterA);
        return;
    }

    // ---- INTRO MODE: PHASE 2 = PLAYER INFO CARD (0.32..1.00) ----
    float p = (t - 0.32f) / 0.68f;
    float slideIn = wipe_detail::EaseOutCubic(std::clamp(p / 0.24f, 0.0f, 1.0f));
    float cardA   = masterA * std::clamp(p / 0.10f, 0.0f, 1.0f);
    float leftX   = 68.0f * scale - (1.0f - slideIn) * 60.0f * scale;

    // Divider stripe
    const float stripeX = sw * 0.44f + (t - 0.32f) * 32.0f * scale;
    wipe_detail::DrawSlantedBar(dl, stripeX - slant * 0.5f, 38.0f * scale, sh, slant,
                                wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), masterA * 0.14f));
    wipe_detail::DrawSlantedBar(dl, stripeX - slant * 0.5f - 6.0f * scale, 5.0f * scale, sh, slant,
                                wipe_detail::WithAlpha(g_wipe.accentColor, masterA * 0.80f));

    // Faint watermark crest on left side
    wipe_detail::DrawLogoWatermark(dl, logo, sw * 0.28f, sh * 0.52f, sh * 0.90f, cardA * 0.10f);

    // Top-left header: PLAYER HIGHLIGHTS /
    const float hdrY = 58.0f * scale;
    const float hdrSize = 20.0f * scale;
    wipe_detail::DrawTextShadow(dl, font, hdrSize, ImVec2(leftX, hdrY), IM_COL32(255, 255, 255, 255), cardA, "PLAYER");
    ImVec2 pSz = font->CalcTextSizeA(hdrSize, FLT_MAX, 0.0f, "PLAYER ");
    wipe_detail::DrawTextShadow(dl, font, hdrSize, ImVec2(leftX + pSz.x, hdrY), g_wipe.accentColor, cardA, "HIGHLIGHTS");
    ImVec2 hSz = font->CalcTextSizeA(hdrSize, FLT_MAX, 0.0f, "PLAYER HIGHLIGHTS");
    dl->AddQuadFilled(
        ImVec2(leftX + hSz.x + 14.0f * scale, hdrY + hdrSize + 2.0f * scale),
        ImVec2(leftX + hSz.x + 20.0f * scale, hdrY + hdrSize + 2.0f * scale),
        ImVec2(leftX + hSz.x + 30.0f * scale, hdrY - 2.0f * scale),
        ImVec2(leftX + hSz.x + 24.0f * scale, hdrY - 2.0f * scale),
        wipe_detail::WithAlpha(g_wipe.accentColor, cardA)
    );

    // Small team logo + Team Name
    const float teamY = 148.0f * scale;
    float teamTextX = leftX;
    if (logo.id != 0) {
        const float ls = 54.0f * scale;
        wipe_detail::DrawLogoWatermark(dl, logo, leftX + ls * 0.5f, teamY + ls * 0.42f, ls, cardA);
        teamTextX += ls + 16.0f * scale;
    }
    wipe_detail::DrawTextShadow(dl, font, 28.0f * scale, ImVec2(teamTextX, teamY + 8.0f * scale),
                                IM_COL32(255, 255, 255, 255), cardA, g_wipe.teamName);

    // Stacked Player Name (FIRST / larger LAST)
    const float firstY = 232.0f * scale;
    const float lastY  = 292.0f * scale;
    wipe_detail::DrawTextShadow(dl, font, 52.0f * scale, ImVec2(leftX, firstY),
                                IM_COL32(255, 255, 255, 255), cardA, g_wipe.firstName);
    wipe_detail::DrawTextShadow(dl, font, 84.0f * scale, ImVec2(leftX, lastY),
                                IM_COL32(255, 255, 255, 255), cardA, g_wipe.lastName);

    // Thin accent underline + POS | #NUM
    const float lineY = 394.0f * scale;
    dl->AddRectFilled(
        ImVec2(leftX, lineY),
        ImVec2(leftX + 360.0f * scale * slideIn, lineY + 4.0f * scale),
        wipe_detail::WithAlpha(g_wipe.accentColor, cardA)
    );
    if (g_wipe.posNum[0] != '\0') {
        wipe_detail::DrawTextShadow(dl, font, 24.0f * scale, ImVec2(leftX, lineY + 16.0f * scale),
                                    IM_COL32(215, 225, 220, 255), cardA, g_wipe.posNum);
    }

    // Slanted dark stat strip (PTS | REB | AST)
    const float stripY = sh - 156.0f * scale;
    const float stripH = 74.0f * scale;
    const float stripW = 460.0f * scale;
    const float stripSlant = 28.0f * scale;
    dl->AddQuadFilled(
        ImVec2(leftX - 18.0f * scale + stripSlant, stripY),
        ImVec2(leftX + stripW + stripSlant, stripY),
        ImVec2(leftX + stripW, stripY + stripH),
        ImVec2(leftX - 18.0f * scale, stripY + stripH),
        wipe_detail::WithAlpha(IM_COL32(10, 14, 18, 255), cardA * 0.90f)
    );

    const char* labels[3] = { "PTS", "REB", "AST" };
    const int   vals[3]   = { g_wipe.pts, g_wipe.reb, g_wipe.ast };
    const float colW = stripW / 3.0f;
    for (int i = 0; i < 3; ++i) {
        float cx = leftX + i * colW + 18.0f * scale;
        if (i > 0) {
            float dx = leftX + i * colW;
            dl->AddLine(
                ImVec2(dx + stripSlant * 0.45f, stripY + 16.0f * scale),
                ImVec2(dx - stripSlant * 0.15f, stripY + stripH - 16.0f * scale),
                wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), cardA * 0.30f),
                1.5f * scale
            );
        }
        char valBuf[16];
        std::snprintf(valBuf, sizeof(valBuf), "%d", vals[i]);
        wipe_detail::DrawTextShadow(dl, font, 17.0f * scale, ImVec2(cx, stripY + 26.0f * scale),
                                    IM_COL32(180, 195, 190, 255), cardA, labels[i]);
        wipe_detail::DrawTextShadow(dl, font, 38.0f * scale, ImVec2(cx + 46.0f * scale, stripY + 16.0f * scale),
                                    IM_COL32(255, 255, 255, 255), cardA, valBuf);
    }

    // Right-side fallback: giant stylized jersey number when no portrait PNG exists
    // (automatically covered/replaced as soon as /sdcard/PatatasPortraits/<first>_<last>.png is present)
    if (portrait.id == 0) {
        // Extract jersey digits from posNum (e.g. "PG | #5" -> "5")
        const char* hash = std::strchr(g_wipe.posNum, '#');
        const char* numStr = (hash && hash[1] != '\0') ? (hash + 1) : "0";
        const float bigSz = sh * 0.62f;
        ImVec2 nSz = font->CalcTextSizeA(bigSz, FLT_MAX, 0.0f, numStr);
        const float slideR = (1.0f - slideIn) * 80.0f * scale;
        const float nx = sw * 0.72f - nSz.x * 0.5f + slideR;
        const float ny = sh * 0.50f - nSz.y * 0.52f;

        // Subtle shifted echo behind jersey number
        dl->AddText(font, bigSz, ImVec2(nx - 16.0f * scale, ny + 8.0f * scale),
                    wipe_detail::WithAlpha(g_wipe.accentColor, cardA * 0.14f), numStr);
        // Main crisp oversized jersey number
        dl->AddText(font, bigSz, ImVec2(nx, ny),
                    wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), cardA * 0.22f), numStr);
    }

    // Right-side player portrait cutout + 1 shifted ghost echo quad (zero shader cost)
    if (portrait.id != 0) {
        const float pH = sh * 0.90f;
        const float pW = pH * (static_cast<float>(portrait.w) / static_cast<float>(portrait.h));
        const float slideR = (1.0f - slideIn) * 80.0f * scale;
        const float px = sw * 0.74f - pW * 0.5f + slideR;
        const float py = sh - pH;

        dl->AddImage(
            (ImTextureID)(uintptr_t)(portrait.id),
            ImVec2(px - 105.0f * scale, py + 12.0f * scale),
            ImVec2(px - 105.0f * scale + pW * 0.92f, py + 12.0f * scale + pH * 0.92f),
            ImVec2(0, 0), ImVec2(1, 1),
            wipe_detail::WithAlpha(g_wipe.accentColor, cardA * 0.22f)
        );

        dl->AddImage(
            (ImTextureID)(uintptr_t)(portrait.id),
            ImVec2(px, py),
            ImVec2(px + pW, py + pH),
            ImVec2(0, 0), ImVec2(1, 1),
            wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), cardA)
        );
    }
}
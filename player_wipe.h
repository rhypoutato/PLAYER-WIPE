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
static constexpr const char* kStart5Dir      = "/sdcard/PatatasPortraits/starting5/";
static constexpr const char* kStart5DirAlt   = "/storage/emulated/0/PatatasPortraits/starting5/";
static constexpr const char* kPwipeDir       = "/sdcard/PatatasPortraits/playerwipe/";
static constexpr const char* kPwipeDirAlt    = "/storage/emulated/0/PatatasPortraits/playerwipe/";

inline char g_lastImgStatus[96] = "Img:IDLE";
inline ImFont* g_wipeNarrowFont = nullptr;
inline ImFont* g_wipeNameFont   = nullptr; // BarlowCondensed Black Italic
inline ImFont* g_wipeDigitFont  = nullptr; // 0-9 only, 192px, for the giant jersey number

enum WipeMode {
    WIPE_MODE_INTRO_AND_CARD = 0, // Team Crest -> Bold Kinetic Split card -> clear for Replay
    WIPE_MODE_OUTRO_CREST    = 1, // Team Crest outro (covers ending replay wipe cleanly)
    WIPE_MODE_CARD_ONLY      = 2  // Player card over live play (highlight shot with no replay)
};

struct WipeState {
    bool     active;
    WipeMode mode;
    double   start;
    double   duration;        // ~2.30s for Intro+Card, ~1.45s for Outro Crest
    char     firstName[32];
    char     lastName[32];
    char     teamName[48];
    char     posNum[24];
    int      pts;
    int      reb;
    int      ast;
    char     portraitKey[64]; // /sdcard/PatatasPortraits/<first>_<last>.png
    char     logoKey[48];     // /sdcard/PatatasPortraits/logos/<team>.png
    ImU32    primaryColor;    // Team primary RGB (right panel + intro/outro bg)
    ImU32    secondaryColor;  // Team secondary RGB (stripes, borders, accents)
};

inline WipeState g_wipe = {
    false, WIPE_MODE_INTRO_AND_CARD, 0.0, 2.30, "", "", "", "", 0, 0, 0, "", "",
    IM_COL32(29, 66, 138, 255), IM_COL32(255, 199, 44, 255)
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
        if (kv.second.id != 0) glDeleteTextures(1, &kv.second.id);
    }
    g_texCache.clear();
}

inline CachedTexture Wipe_GetTexture(const char* dir, const char* dirAlt, const char* key, const char* tag) {
    if (!dir || !key || key[0] == '\0') return {};

    char safeBuf[96];
    size_t slen = 0;
    for (const char* p = key; *p && slen + 1 < sizeof(safeBuf); ++p) {
        unsigned char uc = static_cast<unsigned char>(*p);
        if (std::isalnum(uc) || uc == '_' || uc == '-') {
            safeBuf[slen++] = static_cast<char>(std::tolower(uc));
        }
    }
    safeBuf[slen] = '\0';
    if (slen == 0) return {};

    std::string cacheKey;
    cacheKey.reserve(std::strlen(tag) + 1 + slen);
    cacheKey.append(tag);
    cacheKey.push_back(':');
    cacheKey.append(safeBuf, slen);
    auto it = g_texCache.find(cacheKey);
    if (it != g_texCache.end()) return it->second;
    const std::string safe(safeBuf, slen);

    CachedTexture tex{};
    tex.tried = true;

    if (g_texCache.size() >= 128) Wipe_ClearTexCache();

    char path[256];
    std::snprintf(path, sizeof(path), "%s%s.png", dir, safe.c_str());

    int w = 0, h = 0, ch = 0;
    unsigned char* pixels = stbi_load(path, &w, &h, &ch, 4);
    if (!pixels && dirAlt) {
        std::snprintf(path, sizeof(path), "%s%s.png", dirAlt, safe.c_str());
        pixels = stbi_load(path, &w, &h, &ch, 4);
    }

    if (std::strcmp(tag, "port") == 0 || std::strcmp(tag, "pw") == 0 || std::strcmp(tag, "s5") == 0) {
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
    ImU32 primaryRgb,
    ImU32 secondaryRgb,
    double duration = 2.30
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

    g_wipe.mode           = mode;
    g_wipe.pts            = pts;
    g_wipe.reb            = reb;
    g_wipe.ast            = ast;
    g_wipe.primaryColor   = primaryRgb;
    g_wipe.secondaryColor = secondaryRgb;
    g_wipe.duration       = (mode == WIPE_MODE_OUTRO_CREST) ? std::min(1.25, std::max(0.60, duration)) : std::max(0.60, duration);
    g_wipe.start          = ImGui::GetTime();
    g_wipe.active         = true;
}

inline void Wipe_Dismiss() { g_wipe.active = false; }

inline bool Wipe_IsActive(double now) {
    if (!g_wipe.active) return false;
    double elapsed = now - g_wipe.start;
    if (elapsed < 0.0 || elapsed > g_wipe.duration) {
        g_wipe.active = false;
        return false;
    }
    return true;
}

// Loads from a dedicated subfolder (starting5/ or playerwipe/) first, then falls back to root PatatasPortraits/
// Also tries hyphen<->underscore and stripped variants (fixes e.g. karl-anthony_towns / karl_anthony_towns)
inline CachedTexture Wipe_GetPortrait(const char* subDir, const char* subDirAlt, const char* key, const char* tag) {
    if (!key || key[0] == '\0') return {};
    auto tryKey = [&](const char* k) -> CachedTexture {
        if (!k || k[0] == '\0') return {};
        if (subDir && subDir[0] != '\0') {
            CachedTexture tex = Wipe_GetTexture(subDir, subDirAlt, k, tag);
            if (tex.id != 0) return tex;
        }
        return Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, k, "port");
    };
    CachedTexture tex = tryKey(key);
    if (tex.id != 0) return tex;
    if (std::strchr(key, '-') != nullptr) {
        char under[64], stripped[64];
        size_t u = 0, s = 0;
        for (size_t i = 0; key[i] != '\0' && u + 1 < sizeof(under); ++i) {
            if (key[i] == '-') {
                under[u++] = '_';
            } else {
                under[u++] = key[i];
                if (s + 1 < sizeof(stripped)) stripped[s++] = key[i];
            }
        }
        under[u] = '\0';
        stripped[s] = '\0';
        tex = tryKey(under);
        if (tex.id != 0) return tex;
        tex = tryKey(stripped);
        if (tex.id != 0) return tex;
    }
    return {};
}

inline CachedTexture Wipe_LoadTeamLogo(const char* logoKey, const char* teamName) {
    // 1. Try exact short code / logoKey (e.g. "gs.png")
    CachedTexture tex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, logoKey, "logo");
    if (tex.id != 0) return tex;

    // 2. Try last word of teamName lowercased (e.g. "WARRIORS" -> "warriors.png", "PHILADELPHIA 76ERS" -> "76ers.png")
    if (teamName && teamName[0] != '\0') {
        const char* lastWord = teamName;
        for (const char* p = teamName; *p; ++p) {
            if (*p == ' ' && p[1] != '\0' && p[1] != ' ') {
                lastWord = p + 1;
            }
        }
        tex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, lastWord, "logo");
        if (tex.id != 0) return tex;

        // 3. Try full teamName stripped (e.g. "goldenstatewarriors.png")
        tex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, teamName, "logo");
        if (tex.id != 0) return tex;
    }
    return {};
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

// Diagonal split bar leaning top-left -> bottom-right (matches Option B mockup)
inline void DrawDiagBar(ImDrawList* dl, float xTop, float width, float height, float slope, ImU32 col) {
    dl->AddQuadFilled(
        ImVec2(xTop, 0.0f),
        ImVec2(xTop + width, 0.0f),
        ImVec2(xTop + width + slope, height),
        ImVec2(xTop + slope, height),
        col
    );
}

inline void DrawTextShadow(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, float alpha, const char* text) {
    if (!text || text[0] == '\0') return;
    dl->AddText(font, size, ImVec2(pos.x + 2.5f, pos.y + 2.5f), WithAlpha(IM_COL32(0, 0, 0, 255), alpha * 0.65f), text);
    dl->AddText(font, size, pos, WithAlpha(col, alpha), text);
}

// True geometric italic shear on any ImGui font (zero shader cost, razor-sharp)
inline void DrawTextItalic(
    ImDrawList* dl, ImFont* font, float size, ImVec2 pos,
    ImU32 col, float alpha, const char* text, float shear = 0.22f, bool shadow = true
) {
    if (!text || text[0] == '\0') return;
    ImVec2 sz = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const float baseY = pos.y + sz.y * 0.85f;
    auto drawSheared = [&](ImVec2 p, ImU32 c) {
        int vtxStart = dl->VtxBuffer.Size;
        dl->AddText(font, size, p, c, text);
        int vtxEnd = dl->VtxBuffer.Size;
        for (int i = vtxStart; i < vtxEnd; ++i) {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.pos.x += (baseY - v.pos.y) * shear;
        }
    };
    if (shadow) {
        drawSheared(ImVec2(pos.x + 3.0f, pos.y + 3.0f), WithAlpha(IM_COL32(0, 0, 0, 255), alpha * 0.62f));
    }
    drawSheared(pos, WithAlpha(col, alpha));
}

// Top-left NBA 2K27 lockup: uses /sdcard/PatatasPortraits/logos/nba2k27.png if present, else crisp code fallback
inline void DrawNba2k27Lockup(
    ImDrawList* dl, ImFont* font, const CachedTexture& badgePng, const CachedTexture& nbaPng,
    float x, float y, float scale, float alpha
) {
    if (nbaPng.id == 0 && badgePng.id != 0) {
        const float h = 76.0f * scale;
        const float w = h * (static_cast<float>(badgePng.w) / static_cast<float>(badgePng.h));
        dl->AddImage(
            (ImTextureID)(uintptr_t)(badgePng.id),
            ImVec2(x, y), ImVec2(x + w, y + h),
            ImVec2(0, 0), ImVec2(1, 1),
            WithAlpha(IM_COL32(255, 255, 255, 255), alpha)
        );
        return;
    }

    float pillW = 38.0f * scale;
    const float pillH = 78.0f * scale;
    if (nbaPng.id != 0) {
        pillW = pillH * (static_cast<float>(nbaPng.w) / static_cast<float>(nbaPng.h));
        dl->AddImage((ImTextureID)(uintptr_t)(nbaPng.id), ImVec2(x, y), ImVec2(x + pillW, y + pillH),
                     ImVec2(0, 0), ImVec2(1, 1), WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    } else {
    // Crisp vertical NBA pill badge (blue left / red right / white border)
    const float rnd = 7.0f * scale;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + pillW * 0.52f, y + pillH),
                      WithAlpha(IM_COL32(23, 64, 139, 255), alpha), rnd, ImDrawFlags_RoundCornersLeft);
    dl->AddRectFilled(ImVec2(x + pillW * 0.48f, y), ImVec2(x + pillW, y + pillH),
                      WithAlpha(IM_COL32(201, 8, 42, 255), alpha), rnd, ImDrawFlags_RoundCornersRight);
    // Clean stylized white silhouette + "NBA" label inside pill
    dl->AddCircleFilled(ImVec2(x + pillW * 0.50f, y + pillH * 0.22f), 5.5f * scale,
                        WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    ImVec2 bodyPts[4] = {
        ImVec2(x + pillW * 0.34f, y + pillH * 0.30f),
        ImVec2(x + pillW * 0.68f, y + pillH * 0.30f),
        ImVec2(x + pillW * 0.60f, y + pillH * 0.66f),
        ImVec2(x + pillW * 0.38f, y + pillH * 0.66f)
    };
    dl->AddConvexPolyFilled(bodyPts, 4, WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    dl->AddCircleFilled(ImVec2(x + pillW * 0.72f, y + pillH * 0.46f), 4.2f * scale,
                        WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    const float nbaSz = 11.5f * scale;
    ImVec2 nSz = font->CalcTextSizeA(nbaSz, FLT_MAX, 0.0f, "NBA");
    dl->AddText(font, nbaSz, ImVec2(x + (pillW - nSz.x) * 0.5f, y + pillH - nSz.y - 5.0f * scale),
                WithAlpha(IM_COL32(255, 255, 255, 255), alpha), "NBA");
    dl->AddRect(ImVec2(x, y), ImVec2(x + pillW, y + pillH),
                WithAlpha(IM_COL32(255, 255, 255, 255), alpha), rnd, 0, 2.5f * scale);
    }

    // Heavy italic "2K" (red) + "27" (white), widened like the cover art
    ImFont* numFont = g_wipeNameFont ? g_wipeNameFont : font;
    const float numSz = 130.0f * scale;
    const float tx = x + pillW + 14.0f * scale;
    const float ty = y - 32.0f * scale;
    const int vtxStart = dl->VtxBuffer.Size;
    DrawTextShadow(dl, numFont, numSz, ImVec2(tx, ty), IM_COL32(232, 25, 44, 255), alpha, "2K");
    const float kW = numFont->CalcTextSizeA(numSz, FLT_MAX, 0.0f, "2K").x;
    DrawTextShadow(dl, numFont, numSz, ImVec2(tx + kW - 2.0f * scale, ty), IM_COL32(255, 255, 255, 255), alpha, "27");
    for (int i = vtxStart; i < dl->VtxBuffer.Size; ++i) {
        ImDrawVert& v = dl->VtxBuffer[i];
        v.pos.x = tx + (v.pos.x - tx) * 1.3f;
    }
}


inline void DrawLogo(ImDrawList* dl, const CachedTexture& logo, float cx, float cy, float size, float alpha) {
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

inline void DrawCornerBrackets(ImDrawList* dl, float sw, float sh, float scale, ImU32 sec, float alpha) {
    const float m = 22.0f * scale;
    const float len = 36.0f * scale;
    const float th = 3.5f * scale;
    ImU32 cSec = WithAlpha(sec, alpha * 0.90f);
    ImU32 cDim = WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.30f);

    // Top-left subtle bracket
    dl->AddLine(ImVec2(m, m), ImVec2(m + len, m), cDim, 2.0f * scale);
    dl->AddLine(ImVec2(m, m), ImVec2(m, m + len), cDim, 2.0f * scale);
    // Bottom-left subtle bracket
    dl->AddLine(ImVec2(m, sh - m), ImVec2(m + len, sh - m), cDim, 2.0f * scale);
    dl->AddLine(ImVec2(m, sh - m), ImVec2(m, sh - m - len), cDim, 2.0f * scale);
    // Top-right accent bracket
    dl->AddLine(ImVec2(sw - m, m), ImVec2(sw - m - len, m), cSec, th);
    dl->AddLine(ImVec2(sw - m, m), ImVec2(sw - m, m + len), cSec, th);
    // Bottom-right accent bracket
    dl->AddLine(ImVec2(sw - m, sh - m), ImVec2(sw - m - len, sh - m), cSec, th);
    dl->AddLine(ImVec2(sw - m, sh - m), ImVec2(sw - m, sh - m - len), cSec, th);
}

inline float ColorLum(ImU32 col) {
    float r = static_cast<float>((col)       & 0xFF) / 255.0f;
    float g = static_cast<float>((col >> 8)  & 0xFF) / 255.0f;
    float b = static_cast<float>((col >> 16) & 0xFF) / 255.0f;
    return 0.299f * r + 0.587f * g + 0.114f * b;
}

inline ImU32 MixColor(ImU32 a, ImU32 b, float t, float alpha = 1.0f) {
    t = std::clamp(t, 0.0f, 1.0f);
    float ar = static_cast<float>((a)       & 0xFF), ag = static_cast<float>((a >> 8)  & 0xFF), ab = static_cast<float>((a >> 16) & 0xFF);
    float br = static_cast<float>((b)       & 0xFF), bg = static_cast<float>((b >> 8)  & 0xFF), bb = static_cast<float>((b >> 16) & 0xFF);
    int r = static_cast<int>(ar + (br - ar) * t);
    int g = static_cast<int>(ag + (bg - ag) * t);
    int bl = static_cast<int>(ab + (bb - ab) * t);
    int al = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(bl, 0, 255), al);
}

inline bool IsNearMonochrome(ImU32 col) {
    int r = static_cast<int>((col)       & 0xFF);
    int g = static_cast<int>((col >> 8)  & 0xFF);
    int b = static_cast<int>((col >> 16) & 0xFF);
    int mx = std::max({r, g, b});
    int mn = std::min({r, g, b});
    return (mx - mn) < 26;
}

inline void DrawAngledStripe(ImDrawList* dl, float xBL, float yBL, float width, float runX, float riseY, ImU32 col) {
    ImVec2 pts[4] = {
        ImVec2(xBL, yBL),
        ImVec2(xBL + width, yBL),
        ImVec2(xBL + width + runX, yBL - riseY),
        ImVec2(xBL + runX, yBL - riseY)
    };
    dl->AddConvexPolyFilled(pts, 4, col);
}

inline void DrawTechCorners(ImDrawList* dl, float sw, float sh, float scale, ImU32 sec, float alpha) {
    const float m = 18.0f * scale;
    const float outerLen = 58.0f * scale;
    const float innerLen = 28.0f * scale;
    const float th = 3.5f * scale;
    const ImU32 cSec = WithAlpha(sec, alpha * 0.95f);
    const ImU32 cWht = WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.85f);

    auto drawOne = [&](float cx, float cy, float sx, float sy) {
        // Outer white L
        dl->AddLine(ImVec2(cx, cy), ImVec2(cx + sx * outerLen, cy), cWht, 2.0f * scale);
        dl->AddLine(ImVec2(cx, cy), ImVec2(cx, cy + sy * outerLen), cWht, 2.0f * scale);
        // Inner bold secondary L
        const float off = 8.0f * scale;
        float ix = cx + sx * off;
        float iy = cy + sy * off;
        dl->AddLine(ImVec2(ix, iy), ImVec2(ix + sx * innerLen, iy), cSec, th);
        dl->AddLine(ImVec2(ix, iy), ImVec2(ix, iy + sy * innerLen), cSec, th);
        // Tiny angled inner notch
        dl->AddLine(ImVec2(ix + sx * innerLen, iy), ImVec2(ix + sx * (innerLen + 8.0f * scale), iy + sy * 8.0f * scale), cSec, 2.0f * scale);
        dl->AddLine(ImVec2(ix, iy + sy * innerLen), ImVec2(ix + sx * 8.0f * scale, iy + sy * (innerLen + 8.0f * scale)), cSec, 2.0f * scale);
    };

    drawOne(m, m, 1.0f, 1.0f);
    drawOne(sw - m, m, -1.0f, 1.0f);
    drawOne(m, sh - m, 1.0f, -1.0f);
    drawOne(sw - m, sh - m, -1.0f, -1.0f);
}

// Variant 2B: Dark Stealth Speed (darker primary-tinted bg + automatic lift for dark/monochrome teams)
inline void DrawTeamCrestScene(
    ImDrawList* dl, ImFont* font, const CachedTexture& logo,
    float sw, float sh, float scale, float /*slope*/,
    ImU32 primary, ImU32 secondary, const char* teamName, float p, float alpha
) {
    const float pop = EaseOutCubic(std::clamp(p / 0.42f, 0.0f, 1.0f));
    const float drift = (p - 0.5f) * 26.0f * scale;
    const float lum = ColorLum(primary);
    const bool isMono = IsNearMonochrome(primary);
    const bool isDarkTeam = (lum < 0.23f) || isMono;

    // Darker shade of team primary for background (lifted slightly for Spurs/Nets/dark teams)
    const ImU32 bgCenter = isMono
        ? IM_COL32(20, 24, 30, static_cast<int>(alpha * 255.0f))
        : (isDarkTeam
            ? MixColor(IM_COL32(14, 18, 26, 255), primary, 0.52f, alpha)
            : Darken(primary, 0.36f, alpha));
    const ImU32 bgEdge = isMono
        ? IM_COL32(11, 13, 17, static_cast<int>(alpha * 255.0f))
        : Darken(bgCenter, 0.62f, alpha);

    // Subtle rich gradient backdrop (zero FBO, zero blur)
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh), bgEdge, bgCenter, bgEdge, bgCenter);

    // High-contrast stripe & title bar fill colors
    ImU32 stripePri = primary;
    ImU32 stripeSec = secondary;
    if (isMono) {
        // Spurs, Nets, etc.: crisp gunmetal steel + bright silver/white pop
        stripePri = IM_COL32(78, 86, 98, 255);
        stripeSec = (ColorLum(secondary) < 0.65f) ? IM_COL32(215, 222, 230, 255) : secondary;
    } else if (isDarkTeam) {
        // Pelicans, Timberwolves, Nuggets, etc.: lift primary so stripes pop cleanly
        stripePri = MixColor(primary, IM_COL32(115, 135, 175, 255), 0.38f, 1.0f);
    }

    // Subtle giant background watermark crest
    DrawLogo(dl, logo, sw * 0.5f, sh * 0.49f, sh * 0.88f, alpha * (isMono ? 0.12f : 0.10f));

    // Kinetic diagonal speed stripes slashing bottom-left -> top-right (left & right clusters)
    const float rise = sh * 0.54f;
    const float run  = sh * 0.48f;
    const float cyBand = sh * 0.72f;
    const float slideL = (1.0f - pop) * -90.0f * scale + drift * 0.6f;
    const float slideR = (1.0f - pop) *  90.0f * scale - drift * 0.6f;

    // Left cluster
    DrawAngledStripe(dl, sw * 0.08f + slideL, cyBand, 118.0f * scale, run * 0.92f, rise * 0.84f, WithAlpha(stripePri, alpha * 0.95f));
    DrawAngledStripe(dl, -20.0f * scale + slideL, cyBand + 34.0f * scale, 64.0f * scale, run * 0.95f, rise * 0.92f, WithAlpha(stripeSec, alpha * 0.98f));
    DrawAngledStripe(dl, -62.0f * scale + slideL, cyBand - 16.0f * scale, 22.0f * scale, run * 0.55f, rise * 0.52f, WithAlpha(stripePri, alpha * 0.78f));
    // Thin crisp white speed lines (left)
    dl->AddLine(ImVec2(sw * 0.04f + slideL, cyBand + 30.0f * scale), ImVec2(sw * 0.04f + slideL + run * 0.52f, cyBand + 30.0f * scale - rise * 0.50f),
                WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.90f), 3.0f * scale);

    // Right cluster
    DrawAngledStripe(dl, sw * 0.64f + slideR, cyBand - 24.0f * scale, 126.0f * scale, run * 0.92f, rise * 0.88f, WithAlpha(stripePri, alpha * 0.95f));
    DrawAngledStripe(dl, sw * 0.80f + slideR, cyBand + 26.0f * scale, 68.0f * scale, run * 0.96f, rise * 0.92f, WithAlpha(stripeSec, alpha * 0.98f));
    DrawAngledStripe(dl, sw * 0.90f + slideR, cyBand - 6.0f * scale, 30.0f * scale, run * 0.45f, rise * 0.42f, WithAlpha(stripePri, alpha * 0.78f));
    // Thin crisp white speed lines (right)
    dl->AddLine(ImVec2(sw * 0.79f + slideR, cyBand - 18.0f * scale), ImVec2(sw * 0.79f + slideR + run * 0.55f, cyBand - 18.0f * scale - rise * 0.52f),
                WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.90f), 3.0f * scale);

    // Center logo framing ring + diamond chevron ticks (pure 2D primitives)
    const float cx = sw * 0.5f;
    const float cy = sh * 0.44f;
    const float crestSz = sh * (0.43f + 0.04f * pop);
    const float ringR = crestSz * 0.59f;

    // Subtle dark backing circle behind crest so logo always reads clean
    dl->AddCircleFilled(ImVec2(cx, cy), ringR * 0.90f, WithAlpha(bgEdge, alpha * 0.92f), 48);
    dl->AddCircle(ImVec2(cx, cy), ringR * 0.90f, WithAlpha(stripePri, alpha * 0.95f), 48, 3.5f * scale);

    // Left & right segmented secondary arcs
    const float arcDeg = 0.88f; // ~50 degrees each half
    dl->PathArcTo(ImVec2(cx, cy), ringR * 1.04f, -arcDeg, arcDeg, 24);
    dl->PathStroke(WithAlpha(stripeSec, alpha * 0.95f), 0, 5.5f * scale);
    dl->PathArcTo(ImVec2(cx, cy), ringR * 1.04f, 3.1415926f - arcDeg, 3.1415926f + arcDeg, 24);
    dl->PathStroke(WithAlpha(stripeSec, alpha * 0.95f), 0, 5.5f * scale);

    // Side diamond chevron pointers
    const float dX = ringR * 1.12f;
    const float dSz = 16.0f * scale;
    ImVec2 lTri[3] = { ImVec2(cx - dX - dSz, cy), ImVec2(cx - dX, cy - dSz * 0.85f), ImVec2(cx - dX, cy + dSz * 0.85f) };
    ImVec2 rTri[3] = { ImVec2(cx + dX + dSz, cy), ImVec2(cx + dX, cy - dSz * 0.85f), ImVec2(cx + dX, cy + dSz * 0.85f) };
    dl->AddConvexPolyFilled(lTri, 3, WithAlpha(stripeSec, alpha));
    dl->AddConvexPolyFilled(rTri, 3, WithAlpha(stripeSec, alpha));

    // Crisp centered crest (or fallback monogram if logo PNG missing)
    if (logo.id != 0) {
        DrawLogo(dl, logo, cx, cy, crestSz, alpha);
    } else {
        const char* tFallback = (teamName && teamName[0]) ? teamName : "NBA";
        char initBuf[4] = {0};
        initBuf[0] = tFallback[0];
        if (tFallback[1]) initBuf[1] = tFallback[1];
        if (tFallback[2]) initBuf[2] = tFallback[2];
        const float iSz = 68.0f * scale;
        ImVec2 is = font->CalcTextSizeA(iSz, FLT_MAX, 0.0f, initBuf);
        DrawTextShadow(dl, font, iSz, ImVec2(cx - is.x * 0.5f, cy - is.y * 0.5f), stripeSec, alpha, initBuf);
    }

    // Slanted title bar bordered with offset secondary accent bars (matches 2B)
    const char* tName = (teamName && teamName[0]) ? teamName : "TEAM NAME";
    const float nameSize = 52.0f * scale;
    ImVec2 tSz = font->CalcTextSizeA(nameSize, FLT_MAX, 0.0f, tName);
    const float barW = std::max(tSz.x + 120.0f * scale, 480.0f * scale) * pop;
    const float barH = 74.0f * scale;
    const float barSlant = 34.0f * scale;
    const float barX = (sw - barW) * 0.5f - barSlant * 0.5f;
    const float barY = sh * 0.755f;

    // Offset secondary top-left & bottom-right accent backing bars
    ImVec2 accTop[4] = {
        ImVec2(barX + barSlant - 8.0f * scale, barY - 6.0f * scale),
        ImVec2(barX + barW * 0.42f + barSlant, barY - 6.0f * scale),
        ImVec2(barX + barW * 0.42f, barY + barH * 0.40f),
        ImVec2(barX - 8.0f * scale, barY + barH * 0.40f)
    };
    ImVec2 accBot[4] = {
        ImVec2(barX + barW * 0.58f + barSlant, barY + barH * 0.60f),
        ImVec2(barX + barW + barSlant + 8.0f * scale, barY + barH * 0.60f),
        ImVec2(barX + barW + 8.0f * scale, barY + barH + 6.0f * scale),
        ImVec2(barX + barW * 0.58f, barY + barH + 6.0f * scale)
    };
    dl->AddConvexPolyFilled(accTop, 4, WithAlpha(stripeSec, alpha * 0.98f));
    dl->AddConvexPolyFilled(accBot, 4, WithAlpha(stripeSec, alpha * 0.98f));

    // Main slanted title bar
    ImVec2 barPts[4] = {
        ImVec2(barX + barSlant, barY),
        ImVec2(barX + barW + barSlant, barY),
        ImVec2(barX + barW, barY + barH),
        ImVec2(barX, barY + barH)
    };
    dl->AddConvexPolyFilled(barPts, 4, WithAlpha(stripePri, alpha * 0.96f));
    dl->AddPolyline(barPts, 4, WithAlpha(stripeSec, alpha * 0.95f), ImDrawFlags_Closed, 2.5f * scale);

    // High-contrast team name centered inside slanted bar
    const ImU32 textCol = (ColorLum(stripePri) > 0.62f) ? IM_COL32(16, 18, 22, 255) : IM_COL32(255, 255, 255, 255);
    if (pop > 0.35f) {
        DrawTextShadow(dl, font, nameSize,
                       ImVec2(sw * 0.5f - tSz.x * 0.5f, barY + (barH - tSz.y) * 0.5f),
                       textCol, alpha * std::min(1.0f, (pop - 0.35f) / 0.35f), tName);
    }

    // NBA badge under the title bar, next to the team crest (skipped when the crest already is the NBA logo)
    if (std::strcmp(g_wipe.logoKey, "nba") != 0) {
        DrawLogo(dl, Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo"), sw * 0.5f, sh * 0.928f, sh * 0.11f, alpha);
    }

    // Crisp dual-tone tech corner brackets
    DrawTechCorners(dl, sw, sh, scale, stripeSec, alpha);
}

inline void DrawSlantedStatBox(
    ImDrawList* dl, ImFont* font, float x, float y, float w, float h,
    float slant, ImU32 secondary, float alpha, int val, const char* label, float scale
) {
    ImVec2 pts[4] = {
        ImVec2(x + slant, y),
        ImVec2(x + w + slant, y),
        ImVec2(x + w, y + h),
        ImVec2(x, y + h)
    };
    dl->AddConvexPolyFilled(pts, 4, WithAlpha(IM_COL32(18, 22, 28, 255), alpha * 0.92f));
    dl->AddPolyline(pts, 4, WithAlpha(secondary, alpha * 0.95f), ImDrawFlags_Closed, 3.0f * scale);

    char numBuf[16];
    std::snprintf(numBuf, sizeof(numBuf), "%d", val);
    ImFont* numFont = g_wipeDigitFont ? g_wipeDigitFont : (g_wipeNarrowFont ? g_wipeNarrowFont : font);
    const float numSz = 66.0f * scale;
    const float lblSz = 20.0f * scale;
    ImVec2 nSz = numFont->CalcTextSizeA(numSz, FLT_MAX, 0.0f, numBuf);
    ImVec2 lSz = font->CalcTextSizeA(lblSz, FLT_MAX, 0.0f, label);

    const float cx = x + (w + slant) * 0.5f;
    DrawTextShadow(dl, numFont, numSz, ImVec2(cx - nSz.x * 0.5f + slant * 0.08f, y + 10.0f * scale), secondary, alpha, numBuf);
    DrawTextShadow(dl, font, lblSz, ImVec2(cx - lSz.x * 0.5f - slant * 0.22f, y + h - lSz.y - 12.0f * scale),
                   IM_COL32(240, 244, 248, 255), alpha, label);
}

} // namespace wipe_detail

// Option B: Bold Kinetic Split (zero blur, zero FBOs, zero idle cost)
inline void Wipe_Draw(bool gameWipeActive = false) {
    const double now = ImGui::GetTime();
    if (!g_wipe.active) return;

    // Keep our overlay 100% opaque while the game's default wipe is still firing
    // so NBA SPORTS 2K27 can never peek out before or after the replay.
    if (gameWipeActive) {
        const double minKeep = (now - g_wipe.start) + 0.18;
        if (minKeep > g_wipe.duration) g_wipe.duration = minKeep;
    }
    if (!Wipe_IsActive(now)) return;

    const float t  = static_cast<float>((now - g_wipe.start) / g_wipe.duration);
    ImGuiIO& io    = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font   = ImGui::GetFont();

    const float sw    = io.DisplaySize.x;
    const float sh    = io.DisplaySize.y;
    const float scale = std::clamp(sh / 720.0f, 0.70f, 2.0f);
    const float slope = 128.0f * scale;

    // Smooth fast-in / fast-out master fade (fully opaque during hold to hide default wipe)
    float masterA = 1.0f;
    if (t < 0.06f) {
        masterA = wipe_detail::EaseOutCubic(t / 0.06f);
    } else if (!gameWipeActive && (g_wipe.duration - (now - g_wipe.start)) < 0.20) {
        const float outT = static_cast<float>((now - g_wipe.start - (g_wipe.duration - 0.20)) / 0.20);
        masterA = 1.0f - wipe_detail::EaseInCubic(outT);
    }
    masterA = std::clamp(masterA, 0.0f, 1.0f);

    const CachedTexture logo     = Wipe_LoadTeamLogo(g_wipe.logoKey, g_wipe.teamName);
    const CachedTexture portrait = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, g_wipe.portraitKey, "pw");

    // ---- OUTRO MODE: TEAM CREST (extended duration covers ending replay wipe) ----
    if (g_wipe.mode == WIPE_MODE_OUTRO_CREST) {
        wipe_detail::DrawTeamCrestScene(dl, font, logo, sw, sh, scale, slope,
                                        g_wipe.primaryColor, g_wipe.secondaryColor,
                                        g_wipe.teamName, t, masterA);
        return;
    }

    // ---- INTRO PHASE 1: TEAM CREST (0.00..0.30) ----
    const float crestEnd = 0.24f;
    if (t < crestEnd) {
        float p = t / 0.20f;
        wipe_detail::DrawTeamCrestScene(dl, font, logo, sw, sh, scale, slope,
                                        g_wipe.primaryColor, g_wipe.secondaryColor,
                                        g_wipe.teamName, p, masterA);
        return;
    }

    // ---- INTRO PHASE 2: OPTION B — BOLD KINETIC SPLIT (0.30..1.00) ----
    float p = (t - crestEnd) / (1.0f - crestEnd);
    float slideIn = wipe_detail::EaseOutCubic(std::clamp(p / 0.24f, 0.0f, 1.0f));
    float cardA   = masterA * std::clamp(p / 0.10f, 0.0f, 1.0f);
    float splitX  = sw * 0.42f;

    // Left matte charcoal half
    dl->AddQuadFilled(
        ImVec2(0, 0), ImVec2(splitX, 0),
        ImVec2(splitX + slope, sh), ImVec2(0, sh),
        wipe_detail::WithAlpha(IM_COL32(20, 22, 26, 255), masterA)
    );
    // Right vibrant team primary half
    const ImU32 pDark = wipe_detail::Darken(g_wipe.primaryColor, 0.78f, masterA);
    const ImU32 cardPri = wipe_detail::IsNearMonochrome(g_wipe.primaryColor)
        ? IM_COL32(62, 70, 82, 255)
        : g_wipe.primaryColor;
    const ImU32 pFull = wipe_detail::WithAlpha(cardPri, masterA);
    dl->AddQuadFilled(
        ImVec2(splitX, 0), ImVec2(sw, 0),
        ImVec2(sw, sh), ImVec2(splitX + slope, sh),
        pFull
    );
    // Subtle dark gradient right edge for depth
    dl->AddRectFilledMultiColor(
        ImVec2(sw * 0.78f, 0), ImVec2(sw, sh),
        wipe_detail::WithAlpha(g_wipe.primaryColor, 0.0f),
        wipe_detail::Darken(g_wipe.primaryColor, 0.55f, masterA * 0.65f),
        wipe_detail::Darken(g_wipe.primaryColor, 0.55f, masterA * 0.65f),
        wipe_detail::WithAlpha(g_wipe.primaryColor, 0.0f)
    );

    // Bold double diagonal stripe (team secondary + crisp white)
    wipe_detail::DrawDiagBar(dl, splitX - 18.0f * scale, 22.0f * scale, sh, slope,
                             wipe_detail::WithAlpha(g_wipe.secondaryColor, masterA));
    wipe_detail::DrawDiagBar(dl, splitX + 4.0f * scale, 18.0f * scale, sh, slope,
                             wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), masterA));
    wipe_detail::DrawDiagBar(dl, splitX + 26.0f * scale, 3.0f * scale, sh, slope,
                             wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), masterA * 0.55f));
    (void)pDark;

    // Corner brackets
    wipe_detail::DrawCornerBrackets(dl, sw, sh, scale, g_wipe.secondaryColor, masterA);

    // ---- LEFT SIDE CONTENT ----
    const float leftX = 76.0f * scale - (1.0f - slideIn) * 60.0f * scale;

    // Top-left NBA 2K27 lockup (more breathable top padding so upper-left never crowds)
    const CachedTexture nbaBadge = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "logo");
    wipe_detail::DrawNba2k27Lockup(dl, font, nbaBadge, Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo"), leftX, 56.0f * scale, scale, cardA);

    // Small team crest + bold team name with generous vertical gap below lockup
    if (std::strcmp(g_wipe.logoKey, "nba") != 0) {
        const float teamY = 186.0f * scale;
        float teamTxtX = leftX;
        if (logo.id != 0) {
            const float ls = 48.0f * scale;
            wipe_detail::DrawLogo(dl, logo, leftX + ls * 0.5f, teamY + 24.0f * scale, ls, cardA);
            teamTxtX += ls + 14.0f * scale;
        }
        wipe_detail::DrawTextShadow(dl, g_wipeNameFont ? g_wipeNameFont : font, 44.0f * scale,
                                    ImVec2(teamTxtX, teamY), g_wipe.secondaryColor, cardA, g_wipe.teamName);
    }

    // Style B: stacked condensed italic name (white FIRST / secondary LAST), cleanly spaced below team row
    ImFont* nameFont = g_wipeNameFont ? g_wipeNameFont : font;
    auto drawName = [&](float size, float y, ImU32 col, const char* text) {
        const float maxW = splitX - leftX;
        const float w = nameFont->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
        if (w > maxW) size *= maxW / w;
        wipe_detail::DrawTextShadow(dl, nameFont, size, ImVec2(leftX, y), col, cardA, text);
    };
    drawName(78.0f * scale, 246.0f * scale, IM_COL32(255, 255, 255, 255), g_wipe.firstName);
    drawName(114.0f * scale, 314.0f * scale, g_wipe.secondaryColor, g_wipe.lastName);

    // Clean rounded dark pill for POS | #NUM
    if (g_wipe.posNum[0] != '\0') {
        const float pTagY = 444.0f * scale;
        const float pTagSz = 24.0f * scale;
        ImVec2 ptSz = font->CalcTextSizeA(pTagSz, FLT_MAX, 0.0f, g_wipe.posNum);
        dl->AddRectFilled(
            ImVec2(leftX, pTagY),
            ImVec2(leftX + ptSz.x + 30.0f * scale, pTagY + 40.0f * scale),
            wipe_detail::WithAlpha(IM_COL32(36, 40, 48, 255), cardA),
            6.0f * scale
        );
        dl->AddText(font, pTagSz, ImVec2(leftX + 15.0f * scale, pTagY + (40.0f * scale - ptSz.y) * 0.5f),
                    wipe_detail::WithAlpha(IM_COL32(245, 248, 250, 255), cardA), g_wipe.posNum);
    }

    // Three separate slanted secondary-bordered stat boxes with condensed bold numerals
    const float boxY = 508.0f * scale;
    const float boxW = 136.0f * scale;
    const float boxH = 112.0f * scale;
    const float boxGap = 18.0f * scale;
    const float boxSlant = 18.0f * scale;
    wipe_detail::DrawSlantedStatBox(dl, font, leftX,                        boxY, boxW, boxH, boxSlant, g_wipe.secondaryColor, cardA, g_wipe.pts, "PTS", scale);
    wipe_detail::DrawSlantedStatBox(dl, font, leftX + (boxW + boxGap),      boxY, boxW, boxH, boxSlant, g_wipe.secondaryColor, cardA, g_wipe.reb, "REB", scale);
    wipe_detail::DrawSlantedStatBox(dl, font, leftX + (boxW + boxGap) * 2,  boxY, boxW, boxH, boxSlant, g_wipe.secondaryColor, cardA, g_wipe.ast, "AST", scale);

    // ---- RIGHT SIDE: GIANT JERSEY NUMBER + PORTRAIT CUTOUT ----
    const float slideR = (1.0f - slideIn) * 80.0f * scale;
    const float rightCenterX = sw * 0.75f + slideR;

    // Giant stylized jersey number behind portrait (brighter when no PNG portrait is present)
    {
        const char* hash = std::strchr(g_wipe.posNum, '#');
        const char* numStr = (hash && hash[1] != '\0') ? (hash + 1) : "0";
        const float bigSz = sh * 0.72f;
        ImFont* digitFont = g_wipeDigitFont ? g_wipeDigitFont : font;
        ImVec2 nSz = digitFont->CalcTextSizeA(bigSz, FLT_MAX, 0.0f, numStr);
        const float nx = rightCenterX - nSz.x * 0.5f;
        const float ny = sh * 0.34f - nSz.y * 0.50f;
        const float numAlpha = (portrait.id == 0) ? 0.38f : 0.26f;
        dl->AddText(digitFont, bigSz, ImVec2(nx, ny),
                    wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), cardA * numAlpha), numStr);
    }

    // Darker-shade duplicate portrait behind main cutout (exact silhouette depth, zero extra GPU cost)
    if (portrait.id != 0) {
        const float pH = sh * 0.90f;
        const float pW = pH * (static_cast<float>(portrait.w) / static_cast<float>(portrait.h));
        const float px = rightCenterX - pW * 0.5f;
        const float py = sh - pH;

        const float sH = pH * 1.07f;
        const float sW = pW * 1.07f;
        const float sx = px - 32.0f * scale - (sW - pW) * 0.5f;
        const float sy = sh - sH;
        dl->AddImage(
            (ImTextureID)(uintptr_t)(portrait.id),
            ImVec2(sx, sy),
            ImVec2(sx + sW, sy + sH),
            ImVec2(0, 0), ImVec2(1, 1),
            wipe_detail::WithAlpha(IM_COL32(26, 32, 46, 255), cardA * 0.68f)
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

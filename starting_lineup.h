#pragma once
// Phase 1: Starting Five (away, then home) — Bulls City × Broadcast Hybrid
// Include after player_wipe.h and scorebug.h.
#include "player_wipe.h"
// Forward-declared because halftime_report.h -> end_quarter.h -> starting_lineup.h
// is included one line before scorebug.h in main.cpp.
extern ImFont* g_sbWideFont;
extern ImFont* g_sbCondFont;
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

static constexpr double kLineupTeamSec = 2.55;  // 1.8s + 0.75s per team
static constexpr double kLineupAwaySec = 2.55;  // away team duration
static constexpr double kLineupMaxSec  = 5.1;   // total: 2.55s away + 2.55s home = 5.1s

struct LineupPlayer {
    char     firstName[32];
    char     lastName[32];
    char     posNum[24];      // "PG | #30"
    char     portraitKey[64];
    uint16_t portraitId;
    int      ovr;
};

struct LineupTeam {
    char         teamName[48];
    char         logoKey[48];
    ImU32        primary;
    ImU32        secondary;
    LineupPlayer players[5];
};

struct LineupData {
    LineupTeam away;
    LineupTeam home;
};

struct LineupState {
    bool       active;
    bool       hold;
    bool       finished; // ran its full time (not dismissed)
    double     start;
    LineupData data;
};

struct LineupTexCache {
    int           teamIdx = -1; // 0 = away, 1 = home
    CachedTexture logo{};
    CachedTexture oppLogo{};
    CachedTexture awayLogo3d{};
    CachedTexture homeLogo3d{};
    CachedTexture nba{};
    CachedTexture portraits[5]{};
};

inline LineupState    g_lineup    = {};
inline LineupTexCache g_lineupTex = {};

inline void Lineup_Trigger(const LineupData& data, bool hold) {
    Wipe_Dismiss();
    Wipe_ClearTexCache(); // so the cache cannot flush mid-frame with 10 portraits
    g_lineupTex     = {};
    g_lineup.data   = data;
    g_lineup.start  = ImGui::GetTime();
    g_lineup.active = true;
    g_lineup.hold     = hold;
    g_lineup.finished = false;
}

inline void Lineup_Dismiss() { g_lineup.active = false; g_lineup.finished = false; }

namespace lineup_detail {

static constexpr const char* kLogo3dDir    = "/sdcard/PatatasPortraits/logos_3d/";
static constexpr const char* kLogo3dDirAlt = "/storage/emulated/0/PatatasPortraits/logos_3d/";

// Coordinates below are pixels of the 1344x756 target canvas
struct Canvas {
    ImDrawList* dl;
    ImFont*     font;
    float       s, ox, oy, alpha;
    ImVec2 P(float x, float y) const { return ImVec2(ox + x * s, oy + y * s); }
    ImU32 C(ImU32 col, float a = 1.0f) const { return wipe_detail::WithAlpha(col, alpha * a); }

    float Width(const char* text, float size, float space) const {
        if (!text || !text[0]) return 0.0f;
        if (space == 0.0f) return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
        float w = 0.0f;
        for (const char* p = text; *p;) {
            const char* e = p + 1;
            while ((*e & 0xC0) == 0x80) ++e;
            w += font->CalcTextSizeA(size, FLT_MAX, 0.0f, p, e).x + space;
            p = e;
        }
        return w > 0.0f ? w - space : 0.0f;
    }

    // Letter-spaced text. align: 0 left, 0.5 center, 1 right. Shrinks to maxW.
    void Text(const char* text, float x, float y, float size, float space, ImU32 col,
              float align = 0.0f, float maxW = 0.0f, bool bold = false) const {
        if (!text || !text[0]) return;
        float w = Width(text, size, space);
        if (maxW > 0.0f && w > maxW) {
            const float k = maxW / w;
            size *= k;
            space *= k;
            w = maxW;
        }
        float cx = x - w * align;
        const ImU32 cc = C(col);
        auto snap = [](ImVec2 v) { return ImVec2(std::floor(v.x + 0.5f), std::floor(v.y + 0.5f)); };
        const bool useShadow = (bold && font != g_sbWideFont && size >= 18.0f);
        const ImU32 shCol = IM_COL32(0, 0, 0, (cc >> IM_COL32_A_SHIFT) * 140 / 255);
        if (space == 0.0f) {
            const ImVec2 pt = snap(P(cx, y));
            if (useShadow) dl->AddText(font, size * s, ImVec2(pt.x, pt.y + 1.0f), shCol, text);
            dl->AddText(font, size * s, pt, cc, text);
            return;
        }
        for (const char* p = text; *p;) {
            const char* e = p + 1;
            while ((*e & 0xC0) == 0x80) ++e;
            const ImVec2 pt = snap(P(cx, y));
            if (useShadow) dl->AddText(font, size * s, ImVec2(pt.x, pt.y + 1.0f), shCol, p, e);
            dl->AddText(font, size * s, pt, cc, p, e);
            cx += font->CalcTextSizeA(size, FLT_MAX, 0.0f, p, e).x + space;
            p = e;
        }
    }
};

static constexpr ImU32 kWhite      = IM_COL32(255, 255, 255, 255);
static constexpr ImU32 kInkDark    = IM_COL32(16, 18, 24, 255);
static constexpr ImU32 kMatteBlack = IM_COL32(5, 6, 8, 255);

inline float Luma(ImU32 col) {
    const float r = static_cast<float>((col >> IM_COL32_R_SHIFT) & 0xFF);
    const float g = static_cast<float>((col >> IM_COL32_G_SHIFT) & 0xFF);
    const float b = static_cast<float>((col >> IM_COL32_B_SHIFT) & 0xFF);
    return 0.299f * r + 0.587f * g + 0.114f * b;
}

inline ImU32 OnColor(ImU32 bg) {
    return (Luma(bg) > 155.0f) ? kInkDark : kWhite;
}

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    const int a = (col >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(r, g, b, a);
}

inline ImU32 MixRgb(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float r  = ((a >> IM_COL32_R_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_R_SHIFT) & 0xFF) * t;
    const float g  = ((a >> IM_COL32_G_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_G_SHIFT) & 0xFF) * t;
    const float bl = ((a >> IM_COL32_B_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_B_SHIFT) & 0xFF) * t;
    return IM_COL32(static_cast<int>(r), static_cast<int>(g), static_cast<int>(bl), 255);
}

// Desaturate and shade a team color into a muted dark broadcast tone (avoids neon/oversaturated fills)
inline ImU32 DesaturateAndShade(ImU32 col, float satKeep, float colorStrength) {
    const float r = static_cast<float>((col >> IM_COL32_R_SHIFT) & 0xFF);
    const float g = static_cast<float>((col >> IM_COL32_G_SHIFT) & 0xFF);
    const float b = static_cast<float>((col >> IM_COL32_B_SHIFT) & 0xFF);
    const float y = 0.299f * r + 0.587f * g + 0.114f * b;
    const ImU32 desat = IM_COL32(
        std::clamp(static_cast<int>(y + (r - y) * satKeep), 0, 255),
        std::clamp(static_cast<int>(y + (g - y) * satKeep), 0, 255),
        std::clamp(static_cast<int>(y + (b - y) * satKeep), 0, 255),
        255
    );
    return MixRgb(kMatteBlack, desat, colorStrength);
}

inline ImU32 PickCardAccent(const LineupTeam& team) {
    char lo[48];
    size_t n = 0;
    for (; team.teamName[n] && n + 1 < sizeof(lo); ++n)
        lo[n] = static_cast<char>(std::tolower(static_cast<unsigned char>(team.teamName[n])));
    lo[n] = '\0';
    if (std::strstr(lo, "heat") || std::strstr(lo, "bulls") || std::strstr(lo, "rockets") ||
        std::strstr(lo, "blazers") || std::strstr(lo, "raptors")) {
        if (team.primary && Luma(team.primary) > 22.0f) return team.primary;
    }
    return team.secondary ? team.secondary : (team.primary ? team.primary : IM_COL32(226, 36, 52, 255));
}

inline void UpperCopy(char* dst, size_t cap, const char* src) {
    if (!cap) return;
    size_t i = 0;
    if (src) {
        for (; src[i] && i + 1 < cap; ++i)
            dst[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(src[i])));
    }
    dst[i] = '\0';
}

inline void LowerCopy(char* dst, size_t cap, const char* src) {
    if (!cap) return;
    size_t i = 0;
    if (src) {
        for (; src[i] && i + 1 < cap; ++i)
            dst[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[i])));
    }
    dst[i] = '\0';
}

inline CachedTexture TryLogo3D(const char* key) {
    if (!key || !key[0]) return {};
    return Wipe_GetTexture(kLogo3dDir, kLogo3dDirAlt, key, "logo3d");
}

inline CachedTexture Wipe_LoadTeamLogo3D(const LineupTeam& team) {
    // 1. Direct attempts using logoKey (verbatim, lowercase, uppercase)
    if (team.logoKey[0]) {
        if (CachedTexture t = TryLogo3D(team.logoKey); t.id != 0) return t;
        char keyLow[48], keyUp[48];
        LowerCopy(keyLow, sizeof(keyLow), team.logoKey);
        UpperCopy(keyUp, sizeof(keyUp), team.logoKey);
        if (std::strcmp(keyLow, team.logoKey) != 0) {
            if (CachedTexture t = TryLogo3D(keyLow); t.id != 0) return t;
        }
        if (std::strcmp(keyUp, team.logoKey) != 0) {
            if (CachedTexture t = TryLogo3D(keyUp); t.id != 0) return t;
        }
    }

    // 2. Resolve 30-team NBA abbreviation, NBA ID, and nickname aliases
    struct NbaTeamEntry {
        const char* abbrLow;
        const char* abbrUp;
        const char* altLow;
        const char* altUp;
        const char* nbaId;
        const char* nick;
    };
    static constexpr NbaTeamEntry kTeams[] = {
        { "atl", "ATL", "",     "",    "1610612737", "hawks"        },
        { "bos", "BOS", "",     "",    "1610612738", "celtics"      },
        { "bkn", "BKN", "brk",  "BRK", "1610612751", "nets"         },
        { "cha", "CHA", "cho",  "CHO", "1610612766", "hornets"      },
        { "chi", "CHI", "",     "",    "1610612741", "bulls"        },
        { "cle", "CLE", "",     "",    "1610612739", "cavaliers"    },
        { "dal", "DAL", "",     "",    "1610612742", "mavericks"    },
        { "den", "DEN", "",     "",    "1610612743", "nuggets"      },
        { "det", "DET", "",     "",    "1610612765", "pistons"      },
        { "gsw", "GSW", "gs",   "GS",  "1610612744", "warriors"     },
        { "hou", "HOU", "",     "",    "1610612745", "rockets"      },
        { "ind", "IND", "",     "",    "1610612754", "pacers"       },
        { "lac", "LAC", "",     "",    "1610612746", "clippers"     },
        { "lal", "LAL", "",     "",    "1610612747", "lakers"       },
        { "mem", "MEM", "",     "",    "1610612763", "grizzlies"    },
        { "mia", "MIA", "",     "",    "1610612748", "heat"         },
        { "mil", "MIL", "",     "",    "1610612749", "bucks"        },
        { "min", "MIN", "",     "",    "1610612750", "timberwolves" },
        { "nop", "NOP", "no",   "NO",  "1610612740", "pelicans"     },
        { "nyk", "NYK", "ny",   "NY",  "1610612752", "knicks"       },
        { "okc", "OKC", "",     "",    "1610612760", "thunder"      },
        { "orl", "ORL", "",     "",    "1610612753", "magic"        },
        { "phi", "PHI", "",     "",    "1610612755", "76ers"        },
        { "phx", "PHX", "pho",  "PHO", "1610612756", "suns"         },
        { "por", "POR", "",     "",    "1610612757", "blazers"      },
        { "sac", "SAC", "",     "",    "1610612758", "kings"        },
        { "sas", "SAS", "sa",   "SA",  "1610612759", "spurs"        },
        { "tor", "TOR", "",     "",    "1610612761", "raptors"      },
        { "uta", "UTA", "utah", "UTAH","1610612762", "jazz"         },
        { "was", "WAS", "wsh",  "WSH", "1610612764", "wizards"      },
    };

    char keyLow[48], nameLow[48];
    LowerCopy(keyLow, sizeof(keyLow), team.logoKey);
    LowerCopy(nameLow, sizeof(nameLow), team.teamName);

    for (const NbaTeamEntry& e : kTeams) {
        const bool matchKey = keyLow[0] && (
            std::strcmp(keyLow, e.abbrLow) == 0 ||
            (e.altLow[0] && std::strcmp(keyLow, e.altLow) == 0) ||
            std::strcmp(keyLow, e.nbaId) == 0 ||
            std::strstr(keyLow, e.nick) != nullptr
        );
        const bool matchName = nameLow[0] && (
            std::strstr(nameLow, e.nick) != nullptr ||
            (std::strcmp(e.abbrLow, "phi") == 0 && std::strstr(nameLow, "sixers") != nullptr) ||
            (std::strcmp(e.abbrLow, "cle") == 0 && std::strstr(nameLow, "cavs") != nullptr) ||
            (std::strcmp(e.abbrLow, "dal") == 0 && std::strstr(nameLow, "mavs") != nullptr) ||
            (std::strcmp(e.abbrLow, "min") == 0 && std::strstr(nameLow, "wolves") != nullptr)
        );
        if (matchKey || matchName) {
            const char* const cands[] = { e.abbrLow, e.abbrUp, e.nbaId, e.altLow, e.altUp, e.nick };
            for (const char* cand : cands) {
                if (CachedTexture t = TryLogo3D(cand); t.id != 0) return t;
            }
            break;
        }
    }

    // 3. Safe fallback to flat 2D team logo if logos_3d file is missing
    return Wipe_LoadTeamLogo(team.logoKey, team.teamName);
}

inline void TeamAbbrFallback(const LineupTeam& team, char* out, size_t cap) {
    if (!cap) return;
    if (team.logoKey[0] && std::strlen(team.logoKey) <= 4) {
        UpperCopy(out, cap, team.logoKey);
        return;
    }
    const char* lastWord = team.teamName;
    for (const char* p = team.teamName; *p; ++p) {
        if (*p == ' ' && p[1]) lastWord = p + 1;
    }
    size_t n = 0;
    for (const char* p = lastWord; *p && n + 1 < std::min<size_t>(cap, 4); ++p) {
        if (std::isalnum(static_cast<unsigned char>(*p)))
            out[n++] = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
    }
    out[n] = '\0';
}

inline void ExtractDigits(const char* posNum, char* out, size_t cap) {
    if (!cap) return;
    out[0] = '\0';
    if (!posNum) return;
    const char* p = std::strchr(posNum, '#');
    p = p ? (p + 1) : posNum;
    size_t n = 0;
    while (*p && n + 1 < cap) {
        if (*p >= '0' && *p <= '9') out[n++] = *p;
        else if (n > 0) break;
        ++p;
    }
    out[n] = '\0';
}

inline void Column(const Canvas& c, const Canvas& wide, const Canvas& cond,
                   const Canvas& nameFont, const Canvas& digits,
                   const LineupTeam& team, const LineupPlayer& p, const CachedTexture& pic,
                   int slot, float x, float y, float w, float h, float revealShift) {
    const float plateH = 74.0f;
    const float bodyH  = h - plateH;
    const float cy     = y + revealShift;
    const ImU32 accent = PickCardAccent(team);
    const ImU32 plateTop  = MixRgb(kInkDark, accent, 0.54f);
    const ImU32 plateBot  = MixRgb(kInkDark, accent, 0.34f);
    const ImU32 trimCol   = (team.secondary && Luma(team.secondary) > 90.0f && team.secondary != accent)
        ? team.secondary
        : MixRgb(accent, kWhite, 0.35f);
    const ImU32 onAcc     = OnColor(plateTop);
    const ImU32 posCol    = (Luma(plateTop) > 155.0f) ? kInkDark : MixRgb(trimCol, kWhite, 0.25f);

    static const char* const kSlot[5] = { "PG", "SG", "SF", "PF", "C" };
    char numStr[8];
    ExtractDigits(p.posNum, numStr, sizeof(numStr));
    char firstUp[32], lastUp[32], posTag[24];
    UpperCopy(firstUp, sizeof(firstUp), p.firstName);
    UpperCopy(lastUp, sizeof(lastUp), p.lastName);
    if (numStr[0])
        std::snprintf(posTag, sizeof(posTag), "%s #%s", kSlot[slot], numStr);
    else
        std::snprintf(posTag, sizeof(posTag), "%s", kSlot[slot]);

    // 1. Backdrop (semi-translucent dark slate so embossed watermarks subtly breathe behind columns)
    c.dl->AddRectFilledMultiColor(
        c.P(x, cy), c.P(x + w, cy + bodyH),
        c.C(IM_COL32(34, 38, 46, 194)), c.C(IM_COL32(30, 34, 42, 194)),
        c.C(IM_COL32(16, 19, 25, 224)), c.C(IM_COL32(16, 19, 25, 224))
    );

    // Clip jersey number + portrait inside the column body
    c.dl->PushClipRect(c.P(x, cy), c.P(x + w, cy + bodyH), true);

    // 2. Faded jersey number behind player shoulders (g_wipeDigitFont)
    if (numStr[0]) {
        const float dSize = (std::strlen(numStr) >= 2) ? 144.0f : 168.0f;
        digits.Text(numStr, x + 4.0f, cy + 28.0f, dSize, -6.0f, IM_COL32(236, 240, 248, 212), 0.0f, w - 6.0f, false);
    }

    // 3. Player portrait cutout standing in front of jersey number (flush to nameplate)
    if (pic.id != 0) {
        const float padX = 2.0f;
        const float px = x + padX;
        const float pw = w - padX * 2.0f;
        const float py = cy + 70.0f;
        const float ph = (bodyH - 70.0f) * 1.14f; // slight bottom overrun clipped cleanly at npY
        const float boxAsp = pw / ph;
        const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
        float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
        if (imgAsp > boxAsp) {
            const float cut = (1.0f - boxAsp / imgAsp) * 0.5f;
            u0 = cut;
            u1 = 1.0f - cut;
        } else {
            v1 = imgAsp / boxAsp;
        }
        c.dl->AddImage((ImTextureID)(uintptr_t)pic.id, c.P(px, py), c.P(px + pw, py + ph),
                       ImVec2(u0, v0), ImVec2(u1, v1), c.C(kWhite));
    } else {
        char initials[3];
        size_t n = 0;
        if (firstUp[0]) initials[n++] = firstUp[0];
        if (lastUp[0])  initials[n++] = lastUp[0];
        initials[n] = '\0';
        wide.Text(initials, x + w * 0.5f, cy + bodyH * 0.44f, 56.0f, 1.0f, accent, 0.5f, w - 16.0f, false);
    }

    // Subtle bottom fade vignette behind nameplate seam
    c.dl->AddRectFilledMultiColor(
        c.P(x, cy + bodyH - 42.0f), c.P(x + w, cy + bodyH),
        c.C(IM_COL32(10, 12, 16, 0)), c.C(IM_COL32(10, 12, 16, 0)),
        c.C(IM_COL32(10, 12, 16, 150)), c.C(IM_COL32(10, 12, 16, 150))
    );

    c.dl->PopClipRect();

    // 4. Nameplate: crisp accent trim bar + team-shaded gradient plate
    const float npY = cy + bodyH;
    c.dl->AddRectFilled(c.P(x + 1.0f, npY), c.P(x + w - 1.0f, npY + 4.0f), c.C(trimCol));
    c.dl->AddRectFilledMultiColor(
        c.P(x + 1.0f, npY + 4.0f), c.P(x + w - 1.0f, npY + plateH),
        c.C(plateTop), c.C(plateTop),
        c.C(plateBot), c.C(ScaleRgb(plateBot, 0.85f))
    );

    // Top row: POS #NUM (g_sbCondFont) + FIRSTNAME (g_wipeNameFont), downscaled ~30% with clean padding
    {
        const float maxMetaW = w - 20.0f;
        float metaFs = 16.5f;
        float metaSp = 0.4f;
        const float posW   = cond.Width(posTag, metaFs, metaSp);
        const float spaceW = cond.Width(" ", metaFs, metaSp);
        const float firstW = firstUp[0] ? nameFont.Width(firstUp, metaFs, metaSp) : 0.0f;
        const float fullW  = posW + (firstUp[0] ? (spaceW + firstW) : 0.0f);
        if (fullW > maxMetaW && fullW > 0.0f) {
            const float k = maxMetaW / fullW;
            metaFs *= k;
            metaSp *= k;
        }
        const float metaX = x + 10.0f;
        const float metaY = npY + 13.0f;
        cond.Text(posTag, metaX, metaY, metaFs, metaSp, posCol, 0.0f, 0.0f, false);
        if (firstUp[0]) {
            const float tagW = cond.Width(posTag, metaFs, metaSp) + cond.Width(" ", metaFs, metaSp);
            nameFont.Text(firstUp, metaX + tagW, metaY, metaFs, metaSp, onAcc, 0.0f,
                          std::max(8.0f, maxMetaW - tagW), false);
        }
    }

    // Bottom row: LASTNAME downscaled ~30% (g_sbWideFont for short names, g_sbCondFont for >= 9 chars)
    const bool longLast = std::strlen(lastUp) >= 9;
    const Canvas& lastCv = (longLast && g_sbCondFont) ? cond : wide;
    lastCv.Text(lastUp, x + 10.0f, npY + (longLast ? 35.0f : 37.0f),
                longLast ? 24.0f : 21.0f, longLast ? 0.4f : 0.3f, onAcc, 0.0f, w - 20.0f, false);

    // Crisp hairline column separator
    c.dl->AddLine(c.P(x + w, cy), c.P(x + w, cy + h), c.C(kWhite, 0.12f), 1.0f * c.s);
}

} // namespace lineup_detail

inline void Lineup_Draw() {
    if (!g_lineup.active) return;
    const double elapsed = ImGui::GetTime() - g_lineup.start;
    const double first   = g_lineup.hold ? kLineupAwaySec : kLineupTeamSec;
    const double total   = g_lineup.hold ? kLineupMaxSec : 2.0 * kLineupTeamSec;
    if (elapsed < 0.0 || elapsed >= total) { g_lineup.active = false; g_lineup.finished = true; return; }

    const bool  home = elapsed >= first;
    const float t    = static_cast<float>(home ? elapsed - first : elapsed);
    const float in   = std::min(t / 0.22f, 1.0f);
    const float out  = std::min(static_cast<float>((home ? total - first : first) - t) / 0.18f, 1.0f);
    const float bgA  = elapsed > total - 0.18 ? out : 1.0f;

    using lineup_detail::kWhite;
    using lineup_detail::kMatteBlack;
    const int teamIdx = home ? 1 : 0;
    const LineupTeam& team    = home ? g_lineup.data.home : g_lineup.data.away;
    const LineupTeam& oppTeam = home ? g_lineup.data.away : g_lineup.data.home;

    // Resolve textures once per team change instead of every frame (FPS optimization)
    if (g_lineupTex.teamIdx != teamIdx) {
        if (g_lineupTex.teamIdx == -1) {
            g_lineupTex.awayLogo3d = lineup_detail::Wipe_LoadTeamLogo3D(g_lineup.data.away);
            g_lineupTex.homeLogo3d = lineup_detail::Wipe_LoadTeamLogo3D(g_lineup.data.home);
        }
        g_lineupTex.teamIdx = teamIdx;
        g_lineupTex.logo    = Wipe_LoadTeamLogo(team.logoKey, team.teamName);
        g_lineupTex.oppLogo = Wipe_LoadTeamLogo(oppTeam.logoKey, oppTeam.teamName);
        g_lineupTex.nba     = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        for (int i = 0; i < 5; ++i) {
            const LineupPlayer& p = team.players[i];
            CachedTexture pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, p.portraitKey, "s5");
            if (pic.id == 0 && p.portraitId != 0) {
                char idKey[16];
                std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(p.portraitId));
                pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, "s5id");
            }
            g_lineupTex.portraits[i] = pic;
        }
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    lineup_detail::Canvas c;
    c.dl    = ImGui::GetForegroundDrawList();
    c.font  = g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont();
    c.s     = std::min(sz.x / 1344.0f, sz.y / 756.0f);
    c.ox    = (sz.x - 1344.0f * c.s) * 0.5f;
    c.oy    = (sz.y - 756.0f * c.s) * 0.5f;
    c.alpha = std::max(0.0f, std::min(in, out));

    // Separated font roles:
    // - wide:      g_sbWideFont (header, footer, short last names)
    // - cond:      g_sbCondFont (TIPOFF, POS #NUM metadata, long last names)
    // - nameFont:  g_wipeNameFont / g_wipeNarrowFont (player first names)
    // - labelFont: g_wipeNarrowFont / fallback (secondary labels like NBA wordmark)
    // - digits:    g_wipeDigitFont (giant faded jersey numbers)
    lineup_detail::Canvas wide = c;
    if (g_sbWideFont) wide.font = g_sbWideFont;
    else if (g_wipeNameFont) wide.font = g_wipeNameFont;

    lineup_detail::Canvas cond = c;
    if (g_sbCondFont) cond.font = g_sbCondFont;
    else if (g_wipeNarrowFont) cond.font = g_wipeNarrowFont;

    lineup_detail::Canvas nameFont = c;
    if (g_wipeNameFont) nameFont.font = g_wipeNameFont;
    else if (g_wipeNarrowFont) nameFont.font = g_wipeNarrowFont;

    lineup_detail::Canvas labelFont = c;
    if (g_wipeNarrowFont) labelFont.font = g_wipeNarrowFont;
    else if (g_wipeNameFont) labelFont.font = g_wipeNameFont;

    lineup_detail::Canvas digits = c;
    if (g_wipeDigitFont) digits.font = g_wipeDigitFont;
    else if (g_wipeNameFont) digits.font = g_wipeNameFont;

    const ImU32 accent = lineup_detail::PickCardAccent(team);

    // 1. Matte-black far-left anchor + split muted/shaded team-colored dark gradient + bottom vignette
    static bool s_slBgTried = false;
    static CachedTexture s_slBgTex{};
    if (!s_slBgTried) {
        s_slBgTried = true;
        s_slBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "matchup_bg", "matchup_bg");
        if (s_slBgTex.id == 0) s_slBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "arena_bg", "arena_bg");
        if (s_slBgTex.id == 0) s_slBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "arena_bg", "arena_bg_alt");
    }
    const ImU32 rawTeam   = (team.primary & 0x00FFFFFFu) ? team.primary : accent;
    const ImU32 rawOpp    = (oppTeam.primary & 0x00FFFFFFu) ? oppTeam.primary : IM_COL32(36, 42, 54, 255);
    const ImU32 midTone   = lineup_detail::DesaturateAndShade(rawOpp,  0.55f, 0.36f);
    const ImU32 rightTone = lineup_detail::DesaturateAndShade(rawTeam, 0.58f, 0.52f);

    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(kMatteBlack, bgA));
    if (s_slBgTex.id != 0) {
        c.dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_slBgTex.id)),
                       ImVec2(0, 0), sz, ImVec2(0, 0), ImVec2(1, 1),
                       wipe_detail::WithAlpha(IM_COL32(190, 198, 212, 255), bgA * 0.22f));
    }

    const float railX0  = 104.0f;
    const float railX1  = 338.0f;
    const float railCx  = (railX0 + railX1) * 0.5f; // 221.0f
    const float anchorX = c.P(railX1, 0.0f).x;
    const float splitX  = sz.x * 0.62f;

    // Matte-black left anchor -> shaded opponent mid-tone -> shaded active-team right-tone
    c.dl->AddRectFilled(ImVec2(0, 0), ImVec2(anchorX, sz.y), wipe_detail::WithAlpha(kMatteBlack, bgA * 0.96f));
    c.dl->AddRectFilledMultiColor(
        ImVec2(anchorX, 0), ImVec2(splitX, sz.y),
        wipe_detail::WithAlpha(kMatteBlack, bgA * 0.95f),
        wipe_detail::WithAlpha(midTone,     bgA * 0.86f),
        wipe_detail::WithAlpha(midTone,     bgA * 0.90f),
        wipe_detail::WithAlpha(kMatteBlack, bgA * 0.97f)
    );
    c.dl->AddRectFilledMultiColor(
        ImVec2(splitX, 0), sz,
        wipe_detail::WithAlpha(midTone,   bgA * 0.86f),
        wipe_detail::WithAlpha(rightTone, bgA * 0.88f),
        wipe_detail::WithAlpha(rightTone, bgA * 0.92f),
        wipe_detail::WithAlpha(midTone,   bgA * 0.90f)
    );

    // Two larger embossed/ghost watermark logos behind the panel (~0.16-0.20 alpha)
    {
        const CachedTexture& wmLeft  = (g_lineupTex.logo.id != 0) ? g_lineupTex.logo : g_lineupTex.oppLogo;
        const CachedTexture& wmRight = (g_lineupTex.oppLogo.id != 0) ? g_lineupTex.oppLogo : g_lineupTex.logo;
        if (wmLeft.id != 0) {
            wipe_detail::DrawLogo(c.dl, wmLeft,
                                  c.P(600.0f, 300.0f).x, c.P(600.0f, 300.0f).y,
                                  610.0f * c.s, c.alpha * 0.19f);
        }
        if (wmRight.id != 0) {
            wipe_detail::DrawLogo(c.dl, wmRight,
                                  c.P(1165.0f, 380.0f).x, c.P(1165.0f, 380.0f).y,
                                  620.0f * c.s, c.alpha * 0.17f);
        }
    }

    // Top & strong bottom dark vignette behind nameplates
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(sz.x, sz.y * 0.22f),
        wipe_detail::WithAlpha(kMatteBlack, bgA * 0.68f), wipe_detail::WithAlpha(kMatteBlack, bgA * 0.68f),
        wipe_detail::WithAlpha(kMatteBlack, 0.0f),        wipe_detail::WithAlpha(kMatteBlack, 0.0f)
    );
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, sz.y * 0.68f), sz,
        wipe_detail::WithAlpha(kMatteBlack, 0.0f),        wipe_detail::WithAlpha(kMatteBlack, 0.0f),
        wipe_detail::WithAlpha(kMatteBlack, bgA * 0.90f), wipe_detail::WithAlpha(kMatteBlack, bgA * 0.90f)
    );

    // 2. Left rail: subtle full-height dark rail band + NBA TIPOFF lockup + paired 3D team logos
    c.dl->AddRectFilled(
        ImVec2(c.P(railX0, 0.0f).x, 0.0f),
        ImVec2(c.P(railX1, 0.0f).x, sz.y),
        wipe_detail::WithAlpha(IM_COL32(28, 32, 39, 255), bgA * 0.48f)
    );

    // Top of left rail: larger NBA logo next to plain aligned NBA / TIPOFF typography (no red pill/box)
    {
        const float markCy = 182.0f;
        const float iconX  = railCx - 64.0f;
        const float txtX   = railCx - 28.0f;
        if (g_lineupTex.nba.id != 0) {
            wipe_detail::DrawLogo(c.dl, g_lineupTex.nba,
                                  c.P(iconX, markCy).x, c.P(iconX, markCy).y,
                                  92.0f * c.s, c.alpha * 0.98f);
        }
        labelFont.Text("NBA", txtX + 2.0f, 136.0f, 25.0f, 1.4f, IM_COL32(232, 236, 244, 245), 0.0f, 146.0f, false);
        cond.Text("TIPOFF", txtX, 162.0f, 62.0f, 0.5f, kWhite, 0.0f, 152.0f, true);
    }

    // Middle of left rail: both 3D team logos scaled up & cleanly paired (no card frames)
    {
        const float logosY    = 392.0f;
        const float logoSize  = 226.0f * c.s;
        const float awayLogoX = 122.0f; // left edge ~9px inside canvas (plus PNG margin)
        const float homeLogoX = 332.0f; // right edge ~445px, clear of colsX = 466px

        auto drawCleanLogo = [&](const LineupTeam& slotTeam, const CachedTexture& logo3d, float cx) {
            if (logo3d.id != 0) {
                wipe_detail::DrawLogo(c.dl, logo3d, c.P(cx, logosY).x, c.P(cx, logosY).y, logoSize, c.alpha);
            } else {
                char abbr[8];
                lineup_detail::TeamAbbrFallback(slotTeam, abbr, sizeof(abbr));
                wide.Text(abbr, cx, logosY - 18.0f, 36.0f, 1.0f, kWhite, 0.5f, 130.0f, false);
            }
        };

        drawCleanLogo(g_lineup.data.away, g_lineupTex.awayLogo3d, awayLogoX);
        drawCleanLogo(g_lineup.data.home, g_lineupTex.homeLogo3d, homeLogoX);
    }

    // Layout constants for main 5-column panel (1344x756)
    const float colsX = 466.0f;
    const float colsW = 840.0f;
    const float colW  = colsW / 5.0f; // 168.0f
    const float hdrY  = 138.0f;
    const float hdrH  = 48.0f;
    const float bodyY = hdrY + hdrH;  // 186.0f
    const float bodyH = 418.0f;
    const float footY = bodyY + bodyH + 8.0f; // 612.0f
    const float footH = 50.0f;

    // 3. Header strip: PRESENTED BY 2K SPORTS + NBA icon
    c.dl->AddRectFilled(c.P(colsX, hdrY), c.P(colsX + colsW, bodyY), c.C(IM_COL32(18, 20, 26, 240)));
    c.dl->AddRectFilled(c.P(colsX, hdrY), c.P(colsX + 5.0f, bodyY), c.C(accent));
    c.dl->AddLine(c.P(colsX, bodyY - 0.5f), c.P(colsX + colsW, bodyY - 0.5f), c.C(kWhite, 0.14f), 1.0f * c.s);
    wide.Text("PRESENTED BY 2K SPORTS", colsX + 18.0f, hdrY + 12.0f, 25.0f, 1.2f, kWhite, 0.0f, colsW - 84.0f, false);
    if (g_lineupTex.nba.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_lineupTex.nba,
                              c.P(colsX + colsW - 26.0f, hdrY + hdrH * 0.50f).x,
                              c.P(colsX + colsW - 26.0f, hdrY + hdrH * 0.50f).y,
                              28.0f * c.s, c.alpha * 0.90f);
    }

    // 4. 5 equal vertical player columns (backdrop -> jersey number -> portrait -> nameplate)
    c.dl->PushClipRect(c.P(colsX, bodyY), c.P(colsX + colsW + 1.0f, bodyY + bodyH + 1.0f), true);
    for (int i = 0; i < 5; ++i) {
        const float ct = std::clamp((t - 0.08f - i * 0.075f) / 0.30f, 0.0f, 1.0f);
        const float cs = (1.0f - wipe_detail::EaseOutCubic(ct)) * 110.0f;
        const float savedA = c.alpha;
        c.alpha = savedA * std::min(1.0f, ct * 1.5f);
        wide.alpha     = c.alpha;
        cond.alpha     = c.alpha;
        nameFont.alpha = c.alpha;
        digits.alpha   = c.alpha;
        lineup_detail::Column(c, wide, cond, nameFont, digits, team, team.players[i],
                              g_lineupTex.portraits[i], i,
                              colsX + i * colW, bodyY, colW, bodyH, cs);
        c.alpha        = savedA;
        wide.alpha     = savedA;
        cond.alpha     = savedA;
        nameFont.alpha = savedA;
        digits.alpha   = savedA;
    }
    c.dl->PopClipRect();

    // Subtle crisp outer border framing header + columns
    c.dl->AddRect(c.P(colsX, hdrY), c.P(colsX + colsW, bodyY + bodyH), c.C(kWhite, 0.14f), 0.0f, 0, 1.0f * c.s);

    // 5. Clean STARTING 5 footer strip with left accent tick
    c.dl->AddRectFilled(c.P(colsX, footY), c.P(colsX + colsW, footY + footH), c.C(IM_COL32(18, 20, 26, 240)));
    c.dl->AddRectFilled(c.P(colsX, footY), c.P(colsX + 5.0f, footY + footH), c.C(accent));
    c.dl->AddRect(c.P(colsX, footY), c.P(colsX + colsW, footY + footH), c.C(kWhite, 0.12f), 0.0f, 0, 1.0f * c.s);
    wide.Text("STARTING 5", colsX + 18.0f, footY + 12.0f, 25.0f, 1.3f, kWhite, 0.0f, colsW - 44.0f, false);

    // Brief staggered skew sweep on each team reveal
    const ImU32 wCols[3] = { team.secondary ? team.secondary : accent, accent, IM_COL32(14, 16, 22, 255) };
    for (int wi = 0; wi < 3; ++wi) {
        const float wtRaw = (t - wi * 0.055f) / 0.34f;
        if (wtRaw > 0.0f && wtRaw < 1.0f) {
            const float wt = wipe_detail::EaseOutCubic(wtRaw);
            const float wx = -320.0f + wt * 2040.0f;
            const ImVec2 sweep[4] = {
                c.P(wx - 110.0f, 0), c.P(wx + 40.0f, 0),
                c.P(wx - 120.0f, 756), c.P(wx - 270.0f, 756)
            };
            c.dl->AddConvexPolyFilled(sweep, 4, wipe_detail::WithAlpha(wCols[wi], (1.0f - wt) * 0.52f));
        }
    }
}
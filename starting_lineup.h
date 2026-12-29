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

static constexpr const char* kLogo3dDir = "/sdcard/PatatasPortraits/logos_3d";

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
        const float boldOff = (size >= 18.0f) ? (size * 0.022f) : 0.0f;
        if (space == 0.0f) {
            const ImVec2 pt = snap(P(cx, y));
            dl->AddText(font, size * s, pt, cc, text);
            if (bold && boldOff > 0.0f) dl->AddText(font, size * s, snap(P(cx + boldOff, y)), cc, text);
            return;
        }
        for (const char* p = text; *p;) {
            const char* e = p + 1;
            while ((*e & 0xC0) == 0x80) ++e;
            const ImVec2 pt = snap(P(cx, y));
            dl->AddText(font, size * s, pt, cc, p, e);
            if (bold && boldOff > 0.0f) dl->AddText(font, size * s, snap(P(cx + boldOff, y)), cc, p, e);
            cx += font->CalcTextSizeA(size, FLT_MAX, 0.0f, p, e).x + space;
            p = e;
        }
    }
};

static constexpr ImU32 kWhite   = IM_COL32(255, 255, 255, 255);
static constexpr ImU32 kInkDark = IM_COL32(16, 18, 24, 255);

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
    return Wipe_GetTexture(kLogo3dDir, kLogo3dDir, key, "logo3d");
}

inline CachedTexture LoadTeamLogo3D(const LineupTeam& team) {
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

    // 2. Resolve NBA abbreviation / team ID / nickname from logoKey or teamName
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

    // 3. Safe fallback to standard 2D team logo if logos_3d file is missing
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

inline void DrawRotatedText(ImDrawList* dl, ImFont* font, float fs, ImVec2 center,
                            ImU32 col, const char* txt, float angleRad, float spacePx = 0.0f) {
    if (!dl || !font || !txt || !txt[0]) return;
    float totalW = 0.0f;
    for (const char* p = txt; *p; ++p) {
        char ch[2] = { *p, '\0' };
        totalW += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, ch).x;
        if (p[1]) totalW += spacePx;
    }
    const ImVec2 base = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, txt);
    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    const ImVec2 tmpCenter(dsz.x * 0.5f, dsz.y * 0.5f);
    const int vStart = dl->VtxBuffer.Size;
    float cx = tmpCenter.x - totalW * 0.5f;
    const float cy = tmpCenter.y - base.y * 0.5f;
    if (spacePx == 0.0f) {
        dl->AddText(font, fs, ImVec2(cx, cy), col, txt);
    } else {
        for (const char* p = txt; *p; ++p) {
            char ch[2] = { *p, '\0' };
            dl->AddText(font, fs, ImVec2(cx, cy), col, ch);
            cx += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, ch).x + spacePx;
        }
    }
    const int vEnd = dl->VtxBuffer.Size;
    const float cs = std::cos(angleRad), sn = std::sin(angleRad);
    for (int i = vStart; i < vEnd; ++i) {
        ImVec2& pos = dl->VtxBuffer[i].pos;
        const float dx = pos.x - tmpCenter.x;
        const float dy = pos.y - tmpCenter.y;
        pos.x = center.x + dx * cs - dy * sn;
        pos.y = center.y + dx * sn + dy * cs;
    }
}

inline void Column(const Canvas& c, const Canvas& wide, const Canvas& cond, const Canvas& digits,
                   const LineupTeam& team, const LineupPlayer& p, const CachedTexture& pic,
                   int slot, float x, float y, float w, float h, float revealShift) {
    const float plateH = 68.0f;
    const float bodyH  = h - plateH;
    const float cy     = y + revealShift;
    const ImU32 accent = PickCardAccent(team);
    const ImU32 accentTop = MixRgb(accent, kWhite, 0.14f);
    const ImU32 accentBot = ScaleRgb(accent, 0.52f);
    const ImU32 onAcc     = OnColor(accent);

    static const char* const kSlot[5] = { "PG", "SG", "SF", "PF", "C" };
    char numStr[8];
    ExtractDigits(p.posNum, numStr, sizeof(numStr));
    char firstUp[32], lastUp[32], metaLine[48];
    UpperCopy(firstUp, sizeof(firstUp), p.firstName);
    UpperCopy(lastUp, sizeof(lastUp), p.lastName);
    if (numStr[0])
        std::snprintf(metaLine, sizeof(metaLine), "%s  #%s  %s", kSlot[slot], numStr, firstUp);
    else
        std::snprintf(metaLine, sizeof(metaLine), "%s  %s", kSlot[slot], firstUp);

    // 1. Backdrop (subtle dark slate top -> deeper bottom)
    c.dl->AddRectFilledMultiColor(
        c.P(x, cy), c.P(x + w, cy + bodyH),
        c.C(IM_COL32(34, 38, 48, 245)), c.C(IM_COL32(30, 34, 43, 245)),
        c.C(IM_COL32(18, 20, 26, 250)), c.C(IM_COL32(18, 20, 26, 250))
    );

    // Clip jersey number + portrait inside the column body
    c.dl->PushClipRect(c.P(x, cy), c.P(x + w, cy + bodyH), true);

    // 2. Huge faded jersey number behind player shoulders
    if (numStr[0]) {
        const float dSize = (std::strlen(numStr) >= 2) ? 124.0f : 146.0f;
        const float dX = x + 8.0f;
        digits.Text(numStr, dX, cy + 12.0f, dSize, -4.0f, IM_COL32(220, 226, 238, 46), 0.0f, w - 12.0f, false);
    }

    // 3. Player portrait standing in front of the ghost jersey number
    if (pic.id != 0) {
        const float padX = 4.0f;
        const float px = x + padX;
        const float pw = w - padX * 2.0f;
        const float py = cy + 62.0f;
        const float ph = bodyH - 62.0f;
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
        wide.Text(initials, x + w * 0.5f, cy + bodyH * 0.44f, 64.0f, 1.0f, accent, 0.5f, w - 20.0f, true);
    }

    // Subtle bottom fade vignette behind nameplate seam
    c.dl->AddRectFilledMultiColor(
        c.P(x, cy + bodyH - 54.0f), c.P(x + w, cy + bodyH),
        c.C(IM_COL32(10, 12, 16, 0)), c.C(IM_COL32(10, 12, 16, 0)),
        c.C(IM_COL32(10, 12, 16, 155)), c.C(IM_COL32(10, 12, 16, 155))
    );

    c.dl->PopClipRect();

    // 4. Nameplate: glossy team-color gradient bar
    const float npY = cy + bodyH;
    c.dl->AddRectFilledMultiColor(
        c.P(x + 2.0f, npY), c.P(x + w - 2.0f, npY + plateH),
        c.C(accentTop), c.C(accent),
        c.C(accentBot), c.C(ScaleRgb(accentBot, 0.85f))
    );
    // Crisp top specular hairline on nameplate
    c.dl->AddLine(c.P(x + 2.0f, npY + 0.5f), c.P(x + w - 2.0f, npY + 0.5f), c.C(kWhite, 0.34f), 1.0f * c.s);

    // Top row: POS #NUM FIRSTNAME (smaller crisp uppercase)
    cond.Text(metaLine, x + 10.0f, npY + 9.0f, 19.0f, 0.5f, onAcc, 0.0f, w - 20.0f, false);
    // Bottom row: bold wide geometric LASTNAME (switch long names >= 10 chars to condensed font)
    const bool longLast = std::strlen(lastUp) >= 10;
    const Canvas& lastCv = (longLast && g_sbCondFont) ? cond : wide;
    lastCv.Text(lastUp, x + 10.0f, npY + (longLast ? 30.0f : 32.0f),
                longLast ? 28.0f : 25.0f, longLast ? 0.5f : 0.4f, onAcc, 0.0f, w - 20.0f, true);

    // Crisp hairline column separator
    c.dl->AddLine(c.P(x + w, cy), c.P(x + w, cy + h), c.C(kWhite, 0.14f), 1.0f * c.s);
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
    const int teamIdx = home ? 1 : 0;
    const LineupTeam& team    = home ? g_lineup.data.home : g_lineup.data.away;
    const LineupTeam& oppTeam = home ? g_lineup.data.away : g_lineup.data.home;

    // Resolve textures once per team change instead of every frame (FPS optimization)
    if (g_lineupTex.teamIdx != teamIdx) {
        if (g_lineupTex.teamIdx == -1) {
            g_lineupTex.awayLogo3d = lineup_detail::LoadTeamLogo3D(g_lineup.data.away);
            g_lineupTex.homeLogo3d = lineup_detail::LoadTeamLogo3D(g_lineup.data.home);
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

    // Wide geometric Bulls City font (EurostileExtendedBlack.ttf embedded in scorebug.h)
    lineup_detail::Canvas wide = c;
    if (g_sbWideFont) wide.font = g_sbWideFont;
    else if (g_wipeNameFont) wide.font = g_wipeNameFont;

    lineup_detail::Canvas cond = c;
    if (g_sbCondFont) cond.font = g_sbCondFont;

    lineup_detail::Canvas digits = c;
    if (g_wipeDigitFont) digits.font = g_wipeDigitFont;
    else if (g_wipeNameFont) digits.font = g_wipeNameFont;

    const ImU32 accent     = lineup_detail::PickCardAccent(team);
    const ImU32 awayAccent = lineup_detail::PickCardAccent(g_lineup.data.away);
    const ImU32 homeAccent = lineup_detail::PickCardAccent(g_lineup.data.home);

    // 1. Split team-colored dark gradient background + optional subtle arena/matchup texture + watermark
    static bool s_slBgTried = false;
    static CachedTexture s_slBgTex{};
    if (!s_slBgTried) {
        s_slBgTried = true;
        s_slBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "matchup_bg", "matchup_bg");
        if (s_slBgTex.id == 0) s_slBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "arena_bg", "arena_bg");
        if (s_slBgTex.id == 0) s_slBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "arena_bg", "arena_bg_alt");
    }
    const ImU32 darkBase  = IM_COL32(9, 11, 16, 255);
    const ImU32 deepBase  = IM_COL32(6, 7, 11, 255);
    const ImU32 rawLeft   = (team.primary & 0x00FFFFFFu) ? team.primary : accent;
    const ImU32 rawRight  = (oppTeam.primary & 0x00FFFFFFu) ? oppTeam.primary : IM_COL32(28, 34, 46, 255);
    const ImU32 leftTop   = lineup_detail::MixRgb(darkBase, rawLeft, 0.36f);
    const ImU32 leftBot   = lineup_detail::MixRgb(deepBase, rawLeft, 0.24f);
    const ImU32 rightTop  = lineup_detail::MixRgb(darkBase, rawRight, 0.30f);
    const ImU32 rightBot  = lineup_detail::MixRgb(deepBase, rawRight, 0.20f);
    const ImU32 midTop    = IM_COL32(11, 13, 19, 255);
    const ImU32 midBot    = IM_COL32(7, 8, 12, 255);

    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(deepBase, bgA));
    if (s_slBgTex.id != 0) {
        c.dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_slBgTex.id)),
                       ImVec2(0, 0), sz, ImVec2(0, 0), ImVec2(1, 1),
                       wipe_detail::WithAlpha(IM_COL32(190, 200, 218, 255), bgA * 0.26f));
    }
    // Seamless left-to-center / center-to-right split team-colored dark gradient
    const float midX = sz.x * 0.50f;
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(midX, sz.y),
        wipe_detail::WithAlpha(leftTop, bgA * 0.88f),
        wipe_detail::WithAlpha(midTop,  bgA * 0.86f),
        wipe_detail::WithAlpha(midBot,  bgA * 0.92f),
        wipe_detail::WithAlpha(leftBot, bgA * 0.92f)
    );
    c.dl->AddRectFilledMultiColor(
        ImVec2(midX, 0), sz,
        wipe_detail::WithAlpha(midTop,   bgA * 0.86f),
        wipe_detail::WithAlpha(rightTop, bgA * 0.88f),
        wipe_detail::WithAlpha(rightBot, bgA * 0.92f),
        wipe_detail::WithAlpha(midBot,   bgA * 0.92f)
    );

    // Subtle background watermark behind the graphic
    if (g_lineupTex.logo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_lineupTex.logo,
                              c.P(210.0f, 390.0f).x, c.P(210.0f, 390.0f).y,
                              520.0f * c.s, c.alpha * 0.065f);
    }

    // Layout constants (1344x756)
    const float panelX   = 44.0f;
    const float wingX    = 112.0f;
    const float wingW    = 148.0f;
    const float colsX    = wingX + wingW; // 260.0f
    const float colsW    = 1030.0f;
    const float colW     = colsW / 5.0f;  // 206.0f
    const float hdrY     = 146.0f;
    const float hdrH     = 46.0f;
    const float bodyY    = hdrY + hdrH;   // 192.0f
    const float bodyH    = 444.0f;
    const float footY    = bodyY + bodyH + 10.0f; // 646.0f
    const float footH    = 50.0f;

    // 2. Left rail backdrop + subtle rail watermark + STARTING 5 + two 3D team logos
    c.dl->AddRectFilled(c.P(panelX, bodyY), c.P(colsX, bodyY + bodyH), c.C(IM_COL32(14, 17, 23, 242)));
    c.dl->AddLine(c.P(wingX, bodyY + 12.0f), c.P(wingX, bodyY + bodyH - 12.0f), c.C(kWhite, 0.10f), 1.0f * c.s);

    c.dl->PushClipRect(c.P(panelX, bodyY), c.P(colsX, bodyY + bodyH), true);
    if (g_lineupTex.logo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_lineupTex.logo,
                              c.P(wingX + wingW * 0.50f, bodyY + bodyH * 0.50f).x,
                              c.P(wingX + wingW * 0.50f, bodyY + bodyH * 0.50f).y,
                              240.0f * c.s, c.alpha * 0.09f);
    }
    c.dl->PopClipRect();

    // Two left-rail 3D team logos (Away top, Home bottom; active team highlighted)
    {
        const float railCx = wingX + wingW * 0.50f;
        const float slotPadX = 12.0f;
        const float slotHalfH = (bodyH - 36.0f) * 0.5f;

        auto drawRailSlot = [&](const LineupTeam& slotTeam, const CachedTexture& logo3d,
                                ImU32 slotAccent, const char* tag, bool isActive, float topY) {
            const float boxX0 = wingX + slotPadX;
            const float boxX1 = colsX - slotPadX;
            const float boxY0 = topY;
            const float boxY1 = topY + slotHalfH - 10.0f;
            const float boxCy = (boxY0 + boxY1) * 0.5f + 6.0f;

            const ImU32 cardBg = isActive
                ? lineup_detail::MixRgb(IM_COL32(18, 22, 30, 255), slotAccent, 0.24f)
                : IM_COL32(18, 21, 28, 255);
            c.dl->AddRectFilled(c.P(boxX0, boxY0), c.P(boxX1, boxY1), c.C(cardBg, isActive ? 0.85f : 0.45f));
            c.dl->AddRect(c.P(boxX0, boxY0), c.P(boxX1, boxY1),
                          c.C(isActive ? slotAccent : kWhite, isActive ? 0.72f : 0.12f), 0.0f, 0,
                          (isActive ? 1.5f : 1.0f) * c.s);
            if (isActive) {
                c.dl->AddRectFilled(c.P(boxX0, boxY0), c.P(boxX1, boxY0 + 3.0f), c.C(slotAccent, 0.95f));
            }
            cond.Text(tag, railCx, boxY0 + 8.0f, 12.0f, 1.2f,
                      isActive ? kWhite : IM_COL32(170, 178, 194, 255), 0.5f, wingW - 32.0f, isActive);

            const float logoAlpha = c.alpha * (isActive ? 1.0f : 0.52f);
            const float logoSize  = (isActive ? 104.0f : 86.0f) * c.s;
            if (logo3d.id != 0) {
                wipe_detail::DrawLogo(c.dl, logo3d, c.P(railCx, boxCy).x, c.P(railCx, boxCy).y, logoSize, logoAlpha);
            } else {
                char abbr[8];
                lineup_detail::TeamAbbrFallback(slotTeam, abbr, sizeof(abbr));
                const float savedA = wide.alpha;
                wide.alpha = logoAlpha;
                wide.Text(abbr, railCx, boxCy - 14.0f, 28.0f, 1.0f,
                          isActive ? kWhite : IM_COL32(180, 188, 204, 255), 0.5f, wingW - 32.0f, true);
                wide.alpha = savedA;
            }
        };

        drawRailSlot(g_lineup.data.away, g_lineupTex.awayLogo3d, awayAccent, "AWAY", !home, bodyY + 14.0f);
        const float midRailY = bodyY + bodyH * 0.50f;
        c.dl->AddLine(c.P(wingX + 18.0f, midRailY), c.P(railCx - 16.0f, midRailY), c.C(kWhite, 0.18f), 1.0f * c.s);
        c.dl->AddLine(c.P(railCx + 16.0f, midRailY), c.P(colsX - 18.0f, midRailY), c.C(kWhite, 0.18f), 1.0f * c.s);
        cond.Text("VS", railCx, midRailY - 7.0f, 13.0f, 0.8f, IM_COL32(196, 204, 218, 220), 0.5f, 0.0f, true);
        drawRailSlot(g_lineup.data.home, g_lineupTex.homeLogo3d, homeAccent, "HOME", home, midRailY + 12.0f);
    }

    // Floating borderless rotated vertical "STARTING 5" — auto-fitted to panel height
    ImFont* rotFont = g_sbWideFont ? g_sbWideFont : (g_wipeNameFont ? g_wipeNameFont : c.font);
    const char* rotLabel = "STARTING 5";
    float rotFs = 38.0f * c.s;
    float rotSpace = 2.0f * c.s;
    float rotW = 0.0f;
    for (const char* q = rotLabel; *q; ++q) {
        char ch[2] = { *q, '\0' };
        rotW += rotFont->CalcTextSizeA(rotFs, FLT_MAX, 0.0f, ch).x;
        if (q[1]) rotW += rotSpace;
    }
    const float rotRawW = rotFont->CalcTextSizeA(rotFs, FLT_MAX, 0.0f, rotLabel).x;
    rotW = std::max(rotW, rotRawW);
    const float maxRotW = (bodyH - 156.0f) * c.s;
    if (rotW > maxRotW && rotW > 0.0f) {
        const float k = (maxRotW / rotW) * 0.88f;
        rotFs *= k;
        rotSpace *= k;
    }
    const ImU32 start5Col = (lineup_detail::Luma(accent) < 75.0f)
        ? lineup_detail::MixRgb(accent, kWhite, 0.45f)
        : accent;
    lineup_detail::DrawRotatedText(
        c.dl, rotFont, rotFs,
        c.P(panelX + 34.0f, bodyY + bodyH * 0.49f),
        c.C(start5Col), rotLabel, -1.5707963f, rotSpace
    );

    // 3. Top-left "NBA TIPOFF" badge + "PRESENTED BY 2K SPORTS" header strip
    c.dl->AddRectFilled(c.P(panelX, hdrY), c.P(colsX - 4.0f, bodyY), c.C(IM_COL32(18, 22, 31, 250)));
    c.dl->AddRectFilled(c.P(panelX, hdrY), c.P(panelX + 3.0f, bodyY), c.C(IM_COL32(29, 66, 138, 255)));
    c.dl->AddRectFilled(c.P(panelX + 3.0f, hdrY), c.P(panelX + 6.0f, bodyY), c.C(IM_COL32(200, 16, 46, 255)));
    c.dl->AddRect(c.P(panelX, hdrY), c.P(colsX - 4.0f, bodyY), c.C(kWhite, 0.16f), 0.0f, 0, 1.0f * c.s);
    {
        float badgeTextX = panelX + 16.0f;
        if (g_lineupTex.nba.id != 0) {
            wipe_detail::DrawLogo(c.dl, g_lineupTex.nba,
                                  c.P(panelX + 24.0f, hdrY + hdrH * 0.50f).x,
                                  c.P(panelX + 24.0f, hdrY + hdrH * 0.50f).y,
                                  26.0f * c.s, c.alpha * 0.95f);
            badgeTextX = panelX + 42.0f;
        }
        wide.Text("NBA TIPOFF", badgeTextX, hdrY + 13.0f, 17.5f, 0.9f, kWhite,
                  0.0f, (colsX - 12.0f) - badgeTextX, true);
    }

    c.dl->AddRectFilled(c.P(colsX, hdrY), c.P(colsX + colsW, bodyY), c.C(IM_COL32(18, 21, 28, 248)));
    c.dl->AddRectFilled(c.P(colsX, hdrY), c.P(colsX + 6.0f, bodyY), c.C(accent));
    c.dl->AddLine(c.P(colsX, bodyY - 0.5f), c.P(colsX + colsW, bodyY - 0.5f), c.C(kWhite, 0.16f), 1.0f * c.s);
    wide.Text("PRESENTED BY 2K SPORTS", colsX + 20.0f, hdrY + 12.0f, 22.0f, 1.4f, kWhite, 0.0f, colsW - 140.0f, true);
    // Thin diagonal accent bar under header title
    const float accLen = 360.0f;
    c.dl->AddLine(c.P(colsX + 20.0f, bodyY - 4.0f), c.P(colsX + 20.0f + accLen, bodyY - 4.0f), c.C(accent, 0.85f), 2.0f * c.s);
    c.dl->AddLine(c.P(colsX + 20.0f + accLen, bodyY - 4.0f), c.P(colsX + 20.0f + accLen + 14.0f, bodyY - 12.0f), c.C(accent, 0.65f), 1.5f * c.s);

    // Thin vertical team-color border separating left rail and columns
    c.dl->AddLine(c.P(colsX, bodyY), c.P(colsX, bodyY + bodyH), c.C(accent, 0.72f), 2.0f * c.s);

    // 4. 5 equal vertical player columns (backdrop -> jersey number -> portrait -> nameplate)
    c.dl->PushClipRect(c.P(colsX, bodyY), c.P(colsX + colsW + 1.0f, bodyY + bodyH + 1.0f), true);
    for (int i = 0; i < 5; ++i) {
        const float ct = std::clamp((t - 0.08f - i * 0.075f) / 0.30f, 0.0f, 1.0f);
        const float cs = (1.0f - wipe_detail::EaseOutCubic(ct)) * 120.0f;
        const float savedA = c.alpha;
        c.alpha = savedA * std::min(1.0f, ct * 1.5f);
        wide.alpha = c.alpha;
        cond.alpha = c.alpha;
        digits.alpha = c.alpha;
        lineup_detail::Column(c, wide, cond, digits, team, team.players[i],
                              g_lineupTex.portraits[i], i,
                              colsX + i * colW, bodyY, colW, bodyH, cs);
        c.alpha = savedA;
        wide.alpha = savedA;
        cond.alpha = savedA;
        digits.alpha = savedA;
    }
    c.dl->PopClipRect();

    // Crisp outer borders framing left rail + header + columns
    c.dl->AddRect(c.P(panelX, bodyY), c.P(colsX, bodyY + bodyH), c.C(kWhite, 0.14f), 0.0f, 0, 1.0f * c.s);
    c.dl->AddRect(c.P(colsX, hdrY), c.P(colsX + colsW, bodyY + bodyH), c.C(kWhite, 0.16f), 0.0f, 0, 1.0f * c.s);

    // 5. Bottom footer bar: [tick] TEAM NAME   [LOGO] VS [OPP LOGO]
    c.dl->AddRectFilled(c.P(colsX, footY), c.P(colsX + colsW, footY + footH), c.C(IM_COL32(16, 19, 25, 248)));
    c.dl->AddRectFilled(c.P(colsX, footY), c.P(colsX + 6.0f, footY + footH), c.C(accent));
    char teamUp[48];
    lineup_detail::UpperCopy(teamUp, sizeof(teamUp), team.teamName);
    const float teamMaxW = 360.0f;
    wide.Text(teamUp, colsX + 20.0f, footY + 13.0f, 24.0f, 1.2f, kWhite, 0.0f, teamMaxW, true);
    const float teamTxtW = std::min(teamMaxW, wide.Width(teamUp, 24.0f, 1.2f));
    const float vsX = colsX + 20.0f + teamTxtW + 26.0f;
    const float logoCy = footY + footH * 0.50f;
    const CachedTexture& footLogo = (g_lineupTex.logo.id != 0)
        ? g_lineupTex.logo
        : (home ? g_lineupTex.homeLogo3d : g_lineupTex.awayLogo3d);
    const CachedTexture& footOppLogo = (g_lineupTex.oppLogo.id != 0)
        ? g_lineupTex.oppLogo
        : (home ? g_lineupTex.awayLogo3d : g_lineupTex.homeLogo3d);
    if (footLogo.id != 0) {
        c.dl->AddRect(c.P(vsX, logoCy - 18.0f), c.P(vsX + 42.0f, logoCy + 18.0f), c.C(kWhite, 0.22f), 0.0f, 0, 1.0f * c.s);
        wipe_detail::DrawLogo(c.dl, footLogo, c.P(vsX + 21.0f, logoCy).x, c.P(vsX + 21.0f, logoCy).y, 30.0f * c.s, c.alpha);
    }
    cond.Text("VS", vsX + 58.0f, logoCy - 9.0f, 17.0f, 0.8f, IM_COL32(200, 206, 220, 230), 0.5f, 0.0f, true);
    if (footOppLogo.id != 0) {
        const float ox2 = vsX + 74.0f;
        c.dl->AddRect(c.P(ox2, logoCy - 18.0f), c.P(ox2 + 42.0f, logoCy + 18.0f), c.C(kWhite, 0.22f), 0.0f, 0, 1.0f * c.s);
        wipe_detail::DrawLogo(c.dl, footOppLogo, c.P(ox2 + 21.0f, logoCy).x, c.P(ox2 + 21.0f, logoCy).y, 30.0f * c.s, c.alpha);
    }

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
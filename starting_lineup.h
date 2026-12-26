#pragma once
// Phase 1: Starting Five (away, then home) — Minimalist Modern (Enhanced)
// Include after player_wipe.h.
#include "player_wipe.h"

static constexpr double kLineupTeamSec = 2.6;   // late (tip-off) trigger
static constexpr double kLineupAwaySec = 2.6;   // away team duration (fits cleanly after 2.2s Titlecard)
static constexpr double kLineupMaxSec  = 5.2;   // total: 2.6s away + 2.6s home = 7.4s with Titlecard

struct LineupPlayer {
    char firstName[32];
    char lastName[32];
    char posNum[24];      // "PG | #30"
    char     portraitKey[64];
    uint16_t portraitId;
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
    double     start;
    LineupData data;
};

struct LineupTexCache {
    int           teamIdx = -1; // 0 = away, 1 = home
    CachedTexture logo{};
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
    g_lineup.hold   = hold;
}

inline void Lineup_Dismiss() { g_lineup.active = false; }

namespace lineup_detail {

// Coordinates below are pixels of the 1344x756 target mockup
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
        if (maxW > 0.0f && w > maxW) { const float k = maxW / w; size *= k; space *= k; w = maxW; }
        float cx = x - w * align;
        const ImU32 cc = C(col);
        auto snap = [](ImVec2 v) { return ImVec2(std::floor(v.x + 0.5f), std::floor(v.y + 0.5f)); };
        const float boldOff = (size >= 24.0f) ? (size * 0.020f) : 0.0f;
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
static constexpr ImU32 kInkDark = IM_COL32(18, 20, 26, 255);

inline float Luma(ImU32 col) {
    const float r = static_cast<float>((col >> IM_COL32_R_SHIFT) & 0xFF);
    const float g = static_cast<float>((col >> IM_COL32_G_SHIFT) & 0xFF);
    const float b = static_cast<float>((col >> IM_COL32_B_SHIFT) & 0xFF);
    return 0.299f * r + 0.587f * g + 0.114f * b;
}

inline ImU32 OnColor(ImU32 bg) {
    return (Luma(bg) > 150.0f) ? kInkDark : kWhite;
}

inline ImU32 PickCardAccent(const LineupTeam& team) {
    // Prefer distinct team primary for card headers on crimson/red teams (e.g. Heat)
    // while keeping gold/yellow secondary for navy/blue teams (e.g. Pacers).
    char lo[48];
    size_t n = 0;
    for (; team.teamName[n] && n + 1 < sizeof(lo); ++n)
        lo[n] = static_cast<char>(std::tolower(static_cast<unsigned char>(team.teamName[n])));
    lo[n] = '\0';
    if (std::strstr(lo, "heat") || std::strstr(lo, "bulls") || std::strstr(lo, "rockets") ||
        std::strstr(lo, "blazers") || std::strstr(lo, "raptors")) {
        if (team.primary && Luma(team.primary) > 22.0f) return team.primary;
    }
    return team.secondary ? team.secondary : (team.primary ? team.primary : IM_COL32(253, 187, 48, 255));
}

inline void Card(const Canvas& c, const Canvas& big, const LineupTeam& team,
                 const LineupPlayer& p, const CachedTexture& pic, int slot, float x, float y) {
    const float w = 220.0f, h = 398.0f, mid = x + w * 0.5f;
    const float r = 8.0f * c.s;
    const ImU32 accent = PickCardAccent(team);
    const ImU32 accentText = OnColor(accent);

    static const char* const kSlot[5] = { "PG", "SG", "SF", "PF", "C" };
    const char* hash = std::strchr(p.posNum, '#');

    // Outer card shell (matte dark charcoal with subtle lighter slate face)
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + h), c.C(IM_COL32(24, 27, 34, 250)), r);

    // Top team-color header band (matches Minimalist Modern Enhanced mockup)
    const float topBarH = 26.0f;
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + topBarH), c.C(accent), r, ImDrawFlags_RoundCornersTop);

    // Portrait frame inside card
    const float px = x + 6.0f, py = y + topBarH + 4.0f, pw = w - 12.0f, ph = 264.0f;
    c.dl->AddRectFilled(c.P(px, py), c.P(px + pw, py + ph), c.C(IM_COL32(38, 43, 53, 255)), 4.0f * c.s);

    // pic is pre-resolved once per team in g_lineupTex
    if (pic.id != 0) {
        // Cover the box, keeping the top of the image (the head)
        const float boxAsp = pw / ph;
        const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
        float u0 = 0.0f, v1 = 1.0f;
        if (imgAsp > boxAsp) u0 = (1.0f - boxAsp / imgAsp) * 0.5f;
        else                 v1 = imgAsp / boxAsp;
        c.dl->AddImage((ImTextureID)(uintptr_t)pic.id, c.P(px, py), c.P(px + pw, py + ph),
                       ImVec2(u0, 0.0f), ImVec2(1.0f - u0, v1), c.C(kWhite));
    } else {
        const char initials[3] = { p.firstName[0], p.lastName[0], '\0' };
        big.Text(initials, mid, py + 86.0f, 76.0f, 2.0f, accent, 0.5f, pw - 16.0f, true);
        // Helpful key hint if a portrait fails to match (e.g. Scottie Barnes)
        c.Text(p.portraitKey, mid, py + 178.0f, 16.0f, 0.0f, IM_COL32(180, 188, 204, 220), 0.5f, pw - 14.0f);
    }

    // Centered crisp white position pill overlapping the top accent band
    const float pillW = 62.0f, pillH = 26.0f;
    const ImVec2 pLo = c.P(mid - pillW * 0.5f, y + 6.0f);
    const ImVec2 pHi = c.P(mid + pillW * 0.5f, y + 6.0f + pillH);
    c.dl->AddRectFilled(pLo, pHi, c.C(kWhite), 13.0f * c.s);
    Canvas hudPill = c;
    if (ImGui::GetIO().FontDefault) hudPill.font = ImGui::GetIO().FontDefault;
    hudPill.Text(kSlot[slot], mid, y + 8.5f, 20.0f, 0.6f, kInkDark, 0.5f, pillW - 10.0f, true);

    // Subtle divider between portrait and footer name block
    c.dl->AddLine(c.P(px, py + ph + 1.0f), c.P(px + pw, py + ph + 1.0f), c.C(kWhite, 0.20f), 1.0f);

    // High-visibility bold italic player last name
    const float nameY = py + ph + 10.0f;
    big.Text(p.lastName, mid, nameY, 44.0f, 1.0f, kWhite, 0.5f, w - 18.0f, true);

    // Solid high-contrast jersey number pill (#30, #2, #10, #1, #23)
    if (hash) {
        const float nW = 84.0f, nH = 34.0f;
        const float nY = y + h - nH - 12.0f;
        const ImVec2 lo = c.P(mid - nW * 0.5f, nY);
        const ImVec2 hi = c.P(mid + nW * 0.5f, nY + nH);
        c.dl->AddRectFilled(lo, hi, c.C(accent), 17.0f * c.s);
        hudPill.Text(hash, mid, nY + 5.0f, 24.0f, 0.4f, accentText, 0.5f, nW - 12.0f, true);
    }

    // Crisp outer card border
    c.dl->AddRect(c.P(x, y), c.P(x + w, y + h), c.C(kWhite, 0.42f), r, 0, 1.5f * c.s);
}

} // namespace lineup_detail

inline void Lineup_Draw() {
    if (!g_lineup.active) return;
    const double elapsed = ImGui::GetTime() - g_lineup.start;
    const double first = g_lineup.hold ? kLineupAwaySec : kLineupTeamSec;
    const double total = g_lineup.hold ? kLineupMaxSec : 2.0 * kLineupTeamSec;
    if (elapsed < 0.0 || elapsed >= total) { g_lineup.active = false; return; }

    const bool  home = elapsed >= first;
    const float t    = static_cast<float>(home ? elapsed - first : elapsed);
    const float in   = std::min(t / 0.18f, 1.0f);
    const float out  = std::min(static_cast<float>((home ? total - first : first) - t) / 0.18f, 1.0f);
    // Keep opaque background between teams and until the very end so default lineup never peeks through
    const float bgA = elapsed > total - 0.18 ? out : 1.0f;

    using lineup_detail::kWhite;
    const int teamIdx = home ? 1 : 0;
    const LineupTeam& team = home ? g_lineup.data.home : g_lineup.data.away;
    // Resolve textures once per team change instead of every frame (FPS optimization)
    if (g_lineupTex.teamIdx != teamIdx) {
        g_lineupTex.teamIdx = teamIdx;
        g_lineupTex.logo    = Wipe_LoadTeamLogo(team.logoKey, team.teamName);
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

    // Matte deep-charcoal canvas
    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(18, 20, 25, 255), bgA));

    lineup_detail::Canvas big = c;
    if (g_wipeNameFont) big.font = g_wipeNameFont;

    // Subtle team crest watermark on right side behind cards (clean, zero blur)
    const CachedTexture& logo = g_lineupTex.logo;
    if (logo.id != 0) {
        wipe_detail::DrawLogo(c.dl, logo, c.P(960, 355).x, c.P(960, 355).y, 680.0f * c.s, c.alpha * 0.11f);
    }

    // Minimalist hairline frame + crisp team-color corner ticks
    for (const float x : {38.0f, 1306.0f}) {
        c.dl->AddLine(c.P(x, 0), c.P(x, 756), c.C(kWhite, 0.08f), 1.0f);
        c.dl->AddLine(c.P(x, 0), c.P(x, 26), c.C(lineup_detail::PickCardAccent(team)), 2.5f * c.s);
        c.dl->AddLine(c.P(x, 730), c.P(x, 756), c.C(lineup_detail::PickCardAccent(team)), 2.5f * c.s);
    }

    // Top-left NBA 2K27 brand lockup (red italic 2K + white 27, tight kerning)
    const CachedTexture& nba = g_lineupTex.nba;
    if (nba.id != 0) wipe_detail::DrawLogo(c.dl, nba, c.P(82, 82).x, c.P(82, 82).y, 58.0f * c.s, c.alpha);
    const float k2kW = big.Width("2K", 56.0f, -1.0f);
    big.Text("2K", 110.0f, 52.0f, 56.0f, -1.0f, IM_COL32(228, 36, 46, 255), 0.0f, 0.0f, true);
    big.Text("27", 110.0f + k2kW + 3.0f, 52.0f, 56.0f, -1.0f, kWhite, 0.0f, 0.0f, true);

    // Top-right team logo + bold bright white team name
    if (logo.id != 0) wipe_detail::DrawLogo(c.dl, logo, c.P(1038, 94).x, c.P(1038, 94).y, 76.0f * c.s, c.alpha);
    big.Text(team.teamName, 1086.0f, 68.0f, 46.0f, 1.0f, kWhite, 0.0f, 194.0f, true);

    // Main display headline: large bold italic STARTING FIVE + dual-tone underline
    big.Text("STARTING FIVE", 60.0f, 114.0f, 104.0f, 2.0f, kWhite, 0.0f, 760.0f, true);
    c.dl->AddRectFilled(c.P(60, 224), c.P(748, 232), c.C(lineup_detail::PickCardAccent(team)));
    c.dl->AddRectFilled(c.P(60, 235), c.P(748, 241), c.C(team.primary));

    // Subtle full-width separator hairline under header
    c.dl->AddLine(c.P(60, 256), c.P(1284, 256), c.C(kWhite, 0.14f), 1.0f);

    // 5 evenly spaced starter cards with staggered broadcast slide-ups
    const float startX = 60.0f, gap = 26.0f, cardW = 220.0f;
    for (int i = 0; i < 5; ++i) {
        const float ct = std::clamp((t - 0.10f - i * 0.085f) / 0.34f, 0.0f, 1.0f);
        const float cs = (1.0f - wipe_detail::EaseOutCubic(ct)) * 220.0f;
        const float savedA = c.alpha;
        c.alpha = savedA * std::min(1.0f, ct * 1.45f);
        big.alpha = c.alpha;
        lineup_detail::Card(c, big, team, team.players[i], g_lineupTex.portraits[i], i,
                            startX + i * (cardW + gap), 290.0f + cs);
        c.alpha = savedA;
        big.alpha = savedA;
    }

    // 3-stripe staggered skew wipe sweep on each team reveal (matches Starting 5 mockup)
    const ImU32 cardAccent = lineup_detail::PickCardAccent(team);
    const ImU32 wCols[3] = { team.secondary, cardAccent, IM_COL32(16, 17, 23, 255) };
    for (int wi = 0; wi < 3; ++wi) {
        const float wtRaw = (t - wi * 0.06f) / 0.36f;
        if (wtRaw > 0.0f && wtRaw < 1.0f) {
            const float wt = wipe_detail::EaseOutCubic(wtRaw);
            const float wx = -320.0f + wt * 2040.0f;
            const ImVec2 sweep[4] = {
                c.P(wx - 110.0f, 0), c.P(wx + 40.0f, 0),
                c.P(wx - 120.0f, 756), c.P(wx - 270.0f, 756)
            };
            c.dl->AddConvexPolyFilled(sweep, 4, wipe_detail::WithAlpha(wCols[wi], (1.0f - wt) * 0.62f));
        }
    }
}

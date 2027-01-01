#pragma once
// Halftime Intro (1000030030.jpg 2K27 crimson net wipe) & Report (1000030016.png dual-team split card)
// Include after end_quarter.h (reuses ReportTeamStats, QuarterReportData, report_detail, and textures).
#include "end_quarter.h"
#include <atomic>
#include <cmath>

extern ImFont* g_sbMontFont;

static constexpr double kHtMaxSec = 14.0; // safety cap; dismissed automatically when HalftimeShowState_Menu_Draw stops

struct HalftimeState {
    bool              active       = false;
    double            start        = 0.0;
    double            lastDrawSeen = 0.0;
    int               awayFga      = 0;
    int               homeFga      = 0;
    QuarterReportData data         = {};
};

struct HalftimeTexCache {
    bool          loaded      = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture nba{};
    CachedTexture logo2k27{};
    CachedTexture awayLeaderPic{};
    CachedTexture homeLeaderPic{};
};

inline HalftimeState     g_ht           = {};
inline HalftimeTexCache  g_htTex        = {};
inline std::atomic<bool> g_htMenuPinged{false};

inline void Halftime_Trigger(const QuarterReportData& data, int awayFga = 0, int homeFga = 0) {
    EndQuarter_Dismiss();
    Wipe_Dismiss();
    Lineup_Dismiss();
    g_htTex           = {};
    g_ht.data         = data;
    g_ht.awayFga      = awayFga;
    g_ht.homeFga      = homeFga;
    const double now  = ImGui::GetTime();
    g_ht.start        = now;
    g_ht.lastDrawSeen = now;
    g_ht.active       = true;
}

inline void Halftime_PingMenuDraw() {
    g_htMenuPinged.store(true, std::memory_order_relaxed);
}

inline void Halftime_Dismiss() { g_ht.active = false; }

namespace halftime_detail {

inline ImU32 WithA(ImU32 col, float a) {
    const int ai = std::clamp(static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * a), 0, 255);
    return (col & 0x00FFFFFFu) | (static_cast<ImU32>(ai) << IM_COL32_A_SHIFT);
}

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    return IM_COL32(r, g, b, (col >> IM_COL32_A_SHIFT) & 0xFF);
}

inline ImU32 PrimaryColor(const ReportTeamStats& tm, bool isAway) {
    // Prefer exact team primary (avoid PickTeamColors substituting yellow/gold secondary)
    if (tm.primary != 0 && ((tm.primary >> IM_COL32_A_SHIFT) & 0xFF) > 0) {
        return tm.primary | IM_COL32(0, 0, 0, 255);
    }
    return isAway ? IM_COL32(152, 0, 46, 255) : IM_COL32(36, 42, 52, 255);
}

inline void DrawCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, ImU32 col, const char* txt) {
    const ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitLeft(ImDrawList* dl, ImFont* f, float x, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) { fsz *= (maxW / ts.x); ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt); }
    dl->AddText(f, fsz, ImVec2(x, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitRight(ImDrawList* dl, ImFont* f, float xR, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) { fsz *= (maxW / ts.x); ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt); }
    dl->AddText(f, fsz, ImVec2(xR - ts.x, cy - ts.y * 0.5f), col, txt);
}

inline void DrawImageFit(ImDrawList* dl, const CachedTexture& tex, float cx, float cy, float maxW, float maxH, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float asp = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float w = maxW, h = maxW / asp;
    if (h > maxH) { h = maxH; w = maxH * asp; }
    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                 ImVec2(cx - w * 0.5f, cy - h * 0.5f),
                 ImVec2(cx + w * 0.5f, cy + h * 0.5f),
                 ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), alpha));
}

inline CachedTexture LoadLeaderPortrait(const ReportPlayerLeader& lead, const char* tag) {
    if (!lead.valid) return {};
    CachedTexture pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, lead.portraitKey, tag);
    if (pic.id == 0) pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, lead.portraitKey, tag);
    if (pic.id == 0 && lead.portraitId != 0) {
        char idKey[16];
        std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(lead.portraitId));
        pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, tag);
    }
    return pic;
}

// Geometric black basketball-net lattice matching 1000030030.jpg
inline void DrawBlackNetWipe(ImDrawList* dl, float W, float H, float u, float alpha, float rotOffsetDeg = 0.0f, float scale = 1.0f) {
    const ImU32 kBlack = WithA(IM_COL32(8, 8, 8, 255), alpha);
    const float thick = 12.5f * u;
    const float cx = W * 0.5f;
    const float cy = H * 0.5f;
    const int N = 10;

    auto drawRing = [&](float rx, float ry, float rotDeg, float th) {
        const float rad = (rotDeg + rotOffsetDeg) * 3.14159265f / 180.0f;
        for (int i = 0; i < N; ++i) {
            const float a0 = rad + (i * 2.0f * 3.14159265f) / N;
            const float a1 = rad + ((i + 3) * 2.0f * 3.14159265f) / N;
            const ImVec2 p0(cx + std::cos(a0) * rx * scale, cy + std::sin(a0) * ry * scale);
            const ImVec2 p1(cx + std::cos(a1) * rx * scale, cy + std::sin(a1) * ry * scale);
            dl->AddLine(p0, p1, kBlack, th);
        }
    };
    drawRing(W * 0.56f, H * 0.80f, 18.0f, thick);
    drawRing(W * 0.56f, H * 0.80f, 0.0f,  thick * 0.88f);
    drawRing(W * 0.48f, H * 0.68f, 9.0f,  thick * 0.72f);
}

inline void FormatFullName(const ReportPlayerLeader& lead, const char* fallback, char* out, size_t cap) {
    if (lead.firstName[0] && lead.lastName[0]) {
        std::snprintf(out, cap, "%s %s", lead.firstName, lead.lastName);
    } else if (lead.lastName[0]) {
        std::snprintf(out, cap, "%s", lead.lastName);
    } else {
        std::snprintf(out, cap, "%s", fallback ? fallback : "Player");
    }
    bool capNext = true;
    for (size_t i = 0; i < cap && out[i]; ++i) {
        const unsigned char c = static_cast<unsigned char>(out[i]);
        if (c == ' ' || c == '-' || c == '\'' || c == '.') {
            capNext = true;
        } else if (c >= 'A' && c <= 'Z') {
            out[i] = static_cast<char>(capNext ? c : (c + 32));
            capNext = false;
        } else if (c >= 'a' && c <= 'z') {
            out[i] = static_cast<char>(capNext ? (c - 32) : c);
            capNext = false;
        } else {
            capNext = false;
        }
    }
}

} // namespace halftime_detail

inline void Halftime_Draw() {
    if (!g_ht.active) return;
    const double now = ImGui::GetTime();
    if (g_htMenuPinged.exchange(false, std::memory_order_relaxed)) g_ht.lastDrawSeen = now;
    const double elapsed = now - g_ht.start;
    if (elapsed < 0.0 || elapsed >= kHtMaxSec) { g_ht.active = false; return; }

    static constexpr double kIntroSec = 2.05;
    static constexpr double kFadeOut  = 0.25;

    const float inA  = std::min(static_cast<float>(elapsed / 0.16), 1.0f);
    const float outA = std::min(static_cast<float>((kHtMaxSec - elapsed) / kFadeOut), 1.0f);
    const float alpha = std::max(0.0f, std::min(inA, outA));

    const QuarterReportData& d = g_ht.data;

    if (!g_htTex.loaded) {
        g_htTex.loaded        = true;
        g_htTex.awayLogo      = Wipe_LoadTeamLogo(d.away.logoKey, d.away.teamName);
        g_htTex.homeLogo      = Wipe_LoadTeamLogo(d.home.logoKey, d.home.teamName);
        g_htTex.nba           = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_htTex.logo2k27      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "2k27", "logo2k27");
        if (g_htTex.logo2k27.id == 0) g_htTex.logo2k27 = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "logo2k27");
        g_htTex.awayLeaderPic = halftime_detail::LoadLeaderPortrait(d.away.leader, "hta");
        g_htTex.homeLeaderPic = halftime_detail::LoadLeaderPortrait(d.home.leader, "hth");
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float W = sz.x, H = sz.y;
    const float u = std::clamp(H / 720.0f, 0.55f, 2.0f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // Font matching: g_sbMontFont (Montserrat ExtraBold) for headers/scores/names/stats,
    // Barlow SemiBold (ImGui::GetFont()) for tiny muted labels, g_wipeNameFont for fallback 2K27 text
    ImFont* fSans  = g_sbMontFont ? g_sbMontFont : ImGui::GetFont();
    ImFont* fCond  = ImGui::GetFont();
    ImFont* f2K    = g_wipeNameFont ? g_wipeNameFont : fSans;

    // =========================================================================
    // PHASE 1: MULTI-LAYER IRIS WIPE + OVERSIZED 2K27 LOGO (1000030052 + 1000030064)
    // =========================================================================
    if (elapsed < kIntroSec) {
        const ImVec2 ctr(W * 0.5f, H * 0.5f);
        const float maxR = std::sqrt(W * W + H * H) * 0.58f;
        const float prog = static_cast<float>(elapsed / kIntroSec);
        const float rotDeg = prog * 14.0f;

        // Multi-layer incoming iris wipe (0.00s -> 0.58s)
        const float tIn1 = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>(elapsed / 0.34), 0.0f, 1.0f));
        const float tIn2 = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.09) / 0.36), 0.0f, 1.0f));
        const float tIn3 = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.18) / 0.38), 0.0f, 1.0f));
        const float tIn4 = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.25) / 0.36), 0.0f, 1.0f));

        dl->AddCircleFilled(ctr, maxR * tIn1, halftime_detail::WithA(IM_COL32(8, 10, 14, 255), alpha), 72);
        if (tIn1 < 0.99f && tIn1 > 0.02f) {
            dl->AddCircle(ctr, maxR * tIn1, halftime_detail::WithA(IM_COL32(235, 240, 248, 165), alpha), 72, 3.0f * u);
        }
        if (tIn2 > 0.0f) {
            dl->AddCircleFilled(ctr, maxR * tIn2, halftime_detail::WithA(IM_COL32(138, 0, 8, 255), alpha), 72);
            if (tIn2 < 0.99f) dl->AddCircle(ctr, maxR * tIn2, halftime_detail::WithA(IM_COL32(255, 80, 80, 120), alpha), 72, 2.0f * u);
        }
        if (tIn3 > 0.0f) {
            dl->AddCircleFilled(ctr, maxR * tIn3, halftime_detail::WithA(IM_COL32(238, 0, 0, 255), alpha), 72);
        }
        if (tIn4 > 0.02f) {
            const float netScale = 1.24f - 0.24f * tIn4;
            halftime_detail::DrawBlackNetWipe(dl, W, H, u, alpha * tIn4, rotDeg, netScale);
        }

        // Downsized side-by-side [nba.png] + [2k27.png] lockup with subtle dark backing plate so red 2K pops
        const float tLogo = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.30) / 0.34), 0.0f, 1.0f));
        if (tLogo > 0.01f) {
            const float pop = 0.80f + 0.20f * tLogo;
            if (g_htTex.logo2k27.id != 0 && g_htTex.logo2k27.w > 0 && g_htTex.logo2k27.h > 0) {
                const float lockH  = H * 0.24f * pop;
                const float nbaAsp = (g_htTex.nba.id != 0 && g_htTex.nba.h > 0)
                    ? (static_cast<float>(g_htTex.nba.w) / static_cast<float>(g_htTex.nba.h)) : 0.46f;
                const float nbaH   = lockH * 0.94f;
                const float nbaW   = (g_htTex.nba.id != 0) ? (nbaH * nbaAsp) : 0.0f;
                const float kAsp   = static_cast<float>(g_htTex.logo2k27.w) / static_cast<float>(g_htTex.logo2k27.h);
                float kH = lockH * 0.86f;
                float kW = kH * kAsp;
                const float maxKW = W * 0.36f * pop;
                if (kW > maxKW) { kW = maxKW; kH = kW / kAsp; }
                const float gap    = (g_htTex.nba.id != 0) ? (18.0f * u * pop) : 0.0f;
                const float totalW = nbaW + gap + kW;
                const float startX = ctr.x - totalW * 0.5f;

                // Subtle dark charcoal pill behind the lockup so red 2K never vanishes on crimson
                const float padX = 28.0f * u * pop;
                const float padY = 18.0f * u * pop;
                dl->AddRectFilled(
                    ImVec2(startX - padX, ctr.y - lockH * 0.5f - padY),
                    ImVec2(startX + totalW + padX, ctr.y + lockH * 0.5f + padY),
                    halftime_detail::WithA(IM_COL32(12, 14, 18, 228), alpha * tLogo), 14.0f * u
                );
                dl->AddRect(
                    ImVec2(startX - padX, ctr.y - lockH * 0.5f - padY),
                    ImVec2(startX + totalW + padX, ctr.y + lockH * 0.5f + padY),
                    halftime_detail::WithA(IM_COL32(255, 255, 255, 52), alpha * tLogo), 14.0f * u, 0, 1.5f * u
                );
                if (g_htTex.nba.id != 0) {
                    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(g_htTex.nba.id)),
                                 ImVec2(startX, ctr.y - nbaH * 0.5f),
                                 ImVec2(startX + nbaW, ctr.y + nbaH * 0.5f),
                                 ImVec2(0, 0), ImVec2(1, 1),
                                 halftime_detail::WithA(IM_COL32(255, 255, 255, 255), alpha * tLogo));
                }
                dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(g_htTex.logo2k27.id)),
                             ImVec2(startX + nbaW + gap, ctr.y - kH * 0.5f),
                             ImVec2(startX + nbaW + gap + kW, ctr.y + kH * 0.5f),
                             ImVec2(0, 0), ImVec2(1, 1),
                             halftime_detail::WithA(IM_COL32(255, 255, 255, 255), alpha * tLogo));
            } else {
                const float logoH = 160.0f * u * pop;
                const float logoW = (g_htTex.nba.id && g_htTex.nba.h > 0)
                    ? (logoH * (static_cast<float>(g_htTex.nba.w) / static_cast<float>(g_htTex.nba.h)))
                    : (72.0f * u * pop);
                const float fSz = 158.0f * u * pop;
                const float gap = 16.0f * u * pop;
                const ImVec2 sz2K = f2K->CalcTextSizeA(fSz, 10000.0f, 0.0f, "2K");
                const ImVec2 sz27 = f2K->CalcTextSizeA(fSz, 10000.0f, 0.0f, "27");
                const float totalW = logoW + gap + sz2K.x + sz27.x;
                const float startX = ctr.x - totalW * 0.5f;
                if (g_htTex.nba.id != 0) {
                    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(g_htTex.nba.id)),
                                 ImVec2(startX, ctr.y - logoH * 0.5f),
                                 ImVec2(startX + logoW, ctr.y + logoH * 0.5f),
                                 ImVec2(0, 0), ImVec2(1, 1),
                                 halftime_detail::WithA(IM_COL32(255, 255, 255, 255), alpha * tLogo));
                }
                const float tx = startX + logoW + gap;
                dl->AddText(f2K, fSz, ImVec2(tx, ctr.y - sz2K.y * 0.52f),
                            halftime_detail::WithA(IM_COL32(10, 10, 10, 255), alpha * tLogo), "2K");
                dl->AddText(f2K, fSz, ImVec2(tx + sz2K.x, ctr.y - sz27.y * 0.52f),
                            halftime_detail::WithA(IM_COL32(255, 255, 255, 255), alpha * tLogo), "27");
            }
        }

        // Multi-layer outgoing iris wipe (1.58s -> 2.05s) leading smoothly into the Dual-Team Report
        if (elapsed > 1.58) {
            const float o1 = wipe_detail::EaseInCubic(std::clamp(static_cast<float>((elapsed - 1.58) / 0.36), 0.0f, 1.0f));
            const float o2 = wipe_detail::EaseInCubic(std::clamp(static_cast<float>((elapsed - 1.68) / 0.34), 0.0f, 1.0f));
            const float o3 = wipe_detail::EaseInCubic(std::clamp(static_cast<float>((elapsed - 1.76) / 0.29), 0.0f, 1.0f));
            dl->AddCircleFilled(ctr, maxR * o1, halftime_detail::WithA(IM_COL32(14, 18, 26, 255), alpha), 72);
            if (o1 < 0.99f) dl->AddCircle(ctr, maxR * o1, halftime_detail::WithA(IM_COL32(226, 232, 242, 175), alpha), 72, 3.0f * u);
            if (o2 > 0.0f) dl->AddCircleFilled(ctr, maxR * o2, halftime_detail::WithA(IM_COL32(165, 16, 28, 255), alpha), 72);
            if (o3 > 0.0f) dl->AddCircleFilled(ctr, maxR * o3, halftime_detail::WithA(IM_COL32(16, 19, 25, 255), alpha), 72);
        }
        return;
    }

    // =========================================================================
    // PHASE 2: EXACT 1000030016.png DUAL-TEAM HALFTIME REPORT CARD
    // =========================================================================
    const float rIn = std::min(static_cast<float>((elapsed - kIntroSec) / 0.22), 1.0f);
    const float ra = alpha * rIn;

    const ImU32 aPri = halftime_detail::PrimaryColor(d.away, true);
    const ImU32 hPri = halftime_detail::PrimaryColor(d.home, false);
    const ImU32 kWhite = IM_COL32(248, 250, 253, 255);
    const ImU32 kMuted = IM_COL32(176, 184, 198, 255);
    const ImU32 kDark  = IM_COL32(20, 24, 30, 255);

    // 50/50 split dark desaturated backdrop with oversized clipped team logos
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W * 0.5f, H), halftime_detail::WithA(IM_COL32(16, 19, 25, 255), ra));
    dl->AddRectFilled(ImVec2(W * 0.5f, 0), ImVec2(W, H), halftime_detail::WithA(IM_COL32(12, 14, 18, 255), ra));
    dl->PushClipRect(ImVec2(0, 0), ImVec2(W * 0.5f, H), true);
    halftime_detail::DrawImageFit(dl, g_htTex.awayLogo, W * 0.14f, H * 0.5f, H * 0.92f, H * 0.92f, ra * 0.16f);
    dl->PopClipRect();
    dl->PushClipRect(ImVec2(W * 0.5f, 0), ImVec2(W, H), true);
    halftime_detail::DrawImageFit(dl, g_htTex.homeLogo, W * 0.86f, H * 0.5f, H * 0.92f, H * 0.92f, ra * 0.16f);
    dl->PopClipRect();

    // Centered floating card (~82% W x ~78% H)
    const float cardW = W * 0.82f;
    const float cardH = H * 0.78f;
    const float cx0   = std::floor((W - cardW) * 0.5f);
    const float cy0   = std::floor((H - cardH) * 0.5f);
    const float cx1   = cx0 + cardW;
    const float cy1   = cy0 + cardH;
    const float midX  = cx0 + cardW * 0.5f;

    // Soft outer drop shadow
    dl->AddRectFilled(ImVec2(cx0 + 6.0f * u, cy0 + 8.0f * u), ImVec2(cx1 + 6.0f * u, cy1 + 8.0f * u),
                      halftime_detail::WithA(IM_COL32(0, 0, 0, 155), ra), 2.0f * u);

    // Row 1: Metallic silver-white header bar ("HALFTIME REPORT")
    const float hdrH = cardH * 0.125f;
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, cy0), ImVec2(midX, cy0 + hdrH),
        halftime_detail::WithA(IM_COL32(162, 168, 178, 255), ra),
        halftime_detail::WithA(IM_COL32(236, 240, 245, 255), ra),
        halftime_detail::WithA(IM_COL32(204, 210, 219, 255), ra),
        halftime_detail::WithA(IM_COL32(138, 144, 154, 255), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, cy0), ImVec2(cx1, cy0 + hdrH),
        halftime_detail::WithA(IM_COL32(236, 240, 245, 255), ra),
        halftime_detail::WithA(IM_COL32(162, 168, 178, 255), ra),
        halftime_detail::WithA(IM_COL32(138, 144, 154, 255), ra),
        halftime_detail::WithA(IM_COL32(204, 210, 219, 255), ra)
    );
    dl->AddLine(ImVec2(cx0, cy0 + 1.0f * u), ImVec2(cx1, cy0 + 1.0f * u),
                halftime_detail::WithA(IM_COL32(255, 255, 255, 130), ra), 1.0f * u);
    halftime_detail::DrawCentered(dl, fSans, midX, cy0 + hdrH * 0.5f, 40.0f * u,
                                  halftime_detail::WithA(kDark, ra), "HALFTIME REPORT");

    // Row 2: Split team color strips with oversized bleeding logos & team nicknames
    const float stripY0 = cy0 + hdrH;
    const float stripH  = cardH * 0.147f;
    const float stripY1 = stripY0 + stripH;

    char aMascot[48], hMascot[48];
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, aMascot, sizeof(aMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, hMascot, sizeof(hMascot));

    // Left (Away) strip
    dl->AddRectFilled(ImVec2(cx0, stripY0), ImVec2(midX, stripY1), halftime_detail::WithA(aPri, ra));
    dl->PushClipRect(ImVec2(cx0, stripY0), ImVec2(midX, stripY1), true);
    halftime_detail::DrawImageFit(dl, g_htTex.awayLogo, cx0 + 36.0f * u, stripY0 + stripH * 0.56f,
                                  196.0f * u, 196.0f * u, ra);
    dl->PopClipRect();
    halftime_detail::DrawFitRight(dl, fSans, midX - 51.0f * u, stripY0 + stripH * 0.5f, 28.0f * u,
                                  cardW * 0.30f, halftime_detail::WithA(kWhite, ra), aMascot);

    // Right (Home) strip
    dl->AddRectFilled(ImVec2(midX, stripY0), ImVec2(cx1, stripY1), halftime_detail::WithA(hPri, ra));
    dl->PushClipRect(ImVec2(midX, stripY0), ImVec2(cx1, stripY1), true);
    halftime_detail::DrawImageFit(dl, g_htTex.homeLogo, cx1 - 36.0f * u, stripY0 + stripH * 0.56f,
                                  196.0f * u, 196.0f * u, ra);
    dl->PopClipRect();
    halftime_detail::DrawFitLeft(dl, fSans, midX + 51.0f * u, stripY0 + stripH * 0.5f, 28.0f * u,
                                 cardW * 0.30f, halftime_detail::WithA(kWhite, ra), hMascot);

    // Row 3: Symmetric split dark body
    const float bodyY0 = stripY1;
    const float bodyH  = cy1 - bodyY0;
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, bodyY0), ImVec2(cx1, cy1),
        halftime_detail::WithA(IM_COL32(28, 36, 46, 255), ra),
        halftime_detail::WithA(IM_COL32(28, 36, 46, 255), ra),
        halftime_detail::WithA(IM_COL32(14, 18, 24, 255), ra),
        halftime_detail::WithA(IM_COL32(14, 18, 24, 255), ra)
    );

    // Header drop-shadow lip + center seam shadow + hairline dividers
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, stripY0), ImVec2(cx1, stripY0 + 6.0f * u),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 95), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 95), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX - 10.0f * u, bodyY0), ImVec2(midX, cy1),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, bodyY0), ImVec2(midX + 10.0f * u, cy1),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra)
    );
    dl->AddLine(ImVec2(midX, stripY0), ImVec2(midX, cy1), halftime_detail::WithA(IM_COL32(255, 255, 255, 42), ra), 1.0f * u);
    dl->AddRect(ImVec2(cx0, cy0), ImVec2(cx1, cy1), halftime_detail::WithA(IM_COL32(220, 226, 236, 95), ra), 0.0f, 0, 1.2f * u);

    auto drawHalf = [&](bool isAway) {
        const ReportTeamStats& tm = isAway ? d.away : d.home;
        const int fga = isAway ? g_ht.awayFga : g_ht.homeFga;
        const CachedTexture& pic = isAway ? g_htTex.awayLeaderPic : g_htTex.homeLeaderPic;
        const float hx0 = isAway ? cx0 : midX;
        const float hx1 = isAway ? midX : cx1;
        const float hW  = hx1 - hx0;

        // Big recessed score box positioned toward center seam
        const float sbW = 186.0f * u;
        const float sbH = 100.0f * u;
        const float sbY = bodyY0 + 32.0f * u;
        const float sbX0 = isAway ? (hx1 - 47.0f * u - sbW) : (hx0 + 47.0f * u);
        const float sbX1 = sbX0 + sbW;
        dl->AddRectFilled(ImVec2(sbX0 + 2.0f * u, sbY + 3.0f * u), ImVec2(sbX1 + 2.0f * u, sbY + sbH + 3.0f * u),
                          halftime_detail::WithA(IM_COL32(0, 0, 0, 110), ra));
        dl->AddRectFilled(ImVec2(sbX0, sbY), ImVec2(sbX1, sbY + sbH), halftime_detail::WithA(IM_COL32(11, 14, 19, 255), ra));
        dl->AddRect(ImVec2(sbX0, sbY), ImVec2(sbX1, sbY + sbH), halftime_detail::WithA(IM_COL32(255, 255, 255, 46), ra), 0.0f, 0, 1.2f * u);
        dl->AddLine(ImVec2(sbX0 + 1.0f * u, sbY + 1.0f * u), ImVec2(sbX1 - 1.0f * u, sbY + 1.0f * u),
                    halftime_detail::WithA(IM_COL32(0, 0, 0, 160), ra), 1.5f * u);
        dl->AddLine(ImVec2(sbX0 + 1.0f * u, sbY + sbH - 1.0f * u), ImVec2(sbX1 - 1.0f * u, sbY + sbH - 1.0f * u),
                    halftime_detail::WithA(IM_COL32(255, 255, 255, 60), ra), 1.0f * u);
        char scBuf[12];
        std::snprintf(scBuf, sizeof(scBuf), "%d", tm.score);
        halftime_detail::DrawCentered(dl, fSans, (sbX0 + sbX1) * 0.5f, sbY + sbH * 0.5f, 78.0f * u,
                                      halftime_detail::WithA(kWhite, ra), scBuf);

        // 4 compact stat rows: FG% (or FGM if fga==0), REB, AST, STL
        const char* rLbl[4] = { (fga > 0) ? "FG%" : "FGM", "REB", "AST", "STL" };
        char rVal[4][16];
        if (fga > 0) std::snprintf(rVal[0], sizeof(rVal[0]), "%d%%", std::clamp(static_cast<int>(tm.fgm * 100.0f / fga + 0.5f), 0, 100));
        else         std::snprintf(rVal[0], sizeof(rVal[0]), "%d", tm.fgm);
        std::snprintf(rVal[1], sizeof(rVal[1]), "%d", tm.reb);
        std::snprintf(rVal[2], sizeof(rVal[2]), "%d", tm.ast);
        std::snprintf(rVal[3], sizeof(rVal[3]), "%d", tm.stl);

        const float statTop = bodyY0 + 41.0f * u;
        const float statGap = 51.0f * u;
        for (int i = 0; i < 4; ++i) {
            const float ry = statTop + i * statGap + 12.0f * u;
            if (isAway) {
                halftime_detail::DrawFitRight(dl, fCond, hx0 + 100.0f * u, ry, 22.0f * u, 70.0f * u, halftime_detail::WithA(kMuted, ra), rLbl[i]);
                halftime_detail::DrawFitLeft(dl, fSans,  hx0 + 165.0f * u, ry, 44.0f * u, 110.0f * u, halftime_detail::WithA(kWhite, ra), rVal[i]);
            } else {
                halftime_detail::DrawFitRight(dl, fSans, hx1 - 165.0f * u, ry, 44.0f * u, 110.0f * u, halftime_detail::WithA(kWhite, ra), rVal[i]);
                halftime_detail::DrawFitLeft(dl, fCond,  hx1 - 100.0f * u, ry, 22.0f * u, 70.0f * u, halftime_detail::WithA(kMuted, ra), rLbl[i]);
            }
        }

        // Player portrait cutout (inward near center seam, bottom-clipped flush with card bottom)
        const float portW = 240.0f * u;
        const float portH = 240.0f * u;
        const float portCx = isAway ? (hx1 - portW * 0.48f) : (hx0 + portW * 0.48f);
        const float portCy = cy1 - portH * 0.49f;
        dl->PushClipRect(ImVec2(hx0, bodyY0), ImVec2(hx1, cy1), true);
        if (pic.id != 0) {
            halftime_detail::DrawImageFit(dl, pic, portCx, portCy, portW, portH, ra);
        }
        dl->PopClipRect();

        // Outer TOP PERFORMER text stack (tiny muted labels + bold Mont name & stat values)
        char pName[64], vPts[12], vReb[12], vAst[12];
        halftime_detail::FormatFullName(tm.leader, tm.abbrev, pName, sizeof(pName));
        std::snprintf(vPts, sizeof(vPts), "%d", tm.leader.pts);
        std::snprintf(vReb, sizeof(vReb), "%d", tm.leader.reb);
        std::snprintf(vAst, sizeof(vAst), "%d", tm.leader.ast);

        const float txtEdge = isAway ? (hx0 + 28.0f * u) : (hx1 - 28.0f * u);
        const float txtMaxW = hW * 0.72f;
        const float yEye    = cy1 - 115.0f * u;
        const float yNm     = cy1 - 76.0f * u;
        const float ySt     = cy1 - 33.0f * u;
        const ImU32 nameShd = halftime_detail::WithA(IM_COL32(0, 0, 0, 175), ra);
        const float lSz = 18.0f * u;
        const float vSz = 31.0f * u;
        const float kvGap = 6.0f * u;
        const float pGap  = 28.0f * u;
        const char* pLbls[3] = { "PTS", "REB", "AST" };
        const char* pVals[3] = { vPts, vReb, vAst };

        if (isAway) {
            halftime_detail::DrawFitLeft(dl, fCond, txtEdge, yEye, 23.0f * u, txtMaxW, halftime_detail::WithA(kMuted, ra), "TOP PERFORMER");
            halftime_detail::DrawFitLeft(dl, fSans, txtEdge + 1.5f * u, yNm + 1.5f * u, 38.0f * u, txtMaxW, nameShd, pName);
            halftime_detail::DrawFitLeft(dl, fSans, txtEdge, yNm,  38.0f * u, txtMaxW, halftime_detail::WithA(kWhite, ra), pName);
            float sx = txtEdge;
            for (int i = 0; i < 3; ++i) {
                const ImVec2 ls = fCond->CalcTextSizeA(lSz, 1000.0f, 0.0f, pLbls[i]);
                const ImVec2 vs = fSans->CalcTextSizeA(vSz, 1000.0f, 0.0f, pVals[i]);
                dl->AddText(fCond, lSz, ImVec2(sx, ySt - ls.y * 0.42f), halftime_detail::WithA(kMuted, ra), pLbls[i]);
                sx += ls.x + kvGap;
                dl->AddText(fSans, vSz, ImVec2(sx, ySt - vs.y * 0.50f), halftime_detail::WithA(kWhite, ra), pVals[i]);
                sx += vs.x + pGap;
            }
        } else {
            halftime_detail::DrawFitRight(dl, fCond, txtEdge, yEye, 23.0f * u, txtMaxW, halftime_detail::WithA(kMuted, ra), "TOP PERFORMER");
            halftime_detail::DrawFitRight(dl, fSans, txtEdge + 1.5f * u, yNm + 1.5f * u, 38.0f * u, txtMaxW, nameShd, pName);
            halftime_detail::DrawFitRight(dl, fSans, txtEdge, yNm,  38.0f * u, txtMaxW, halftime_detail::WithA(kWhite, ra), pName);
            float sx = txtEdge;
            for (int i = 2; i >= 0; --i) {
                const ImVec2 ls = fCond->CalcTextSizeA(lSz, 1000.0f, 0.0f, pLbls[i]);
                const ImVec2 vs = fSans->CalcTextSizeA(vSz, 1000.0f, 0.0f, pVals[i]);
                sx -= vs.x;
                dl->AddText(fSans, vSz, ImVec2(sx, ySt - vs.y * 0.50f), halftime_detail::WithA(kWhite, ra), pVals[i]);
                sx -= (kvGap + ls.x);
                dl->AddText(fCond, lSz, ImVec2(sx, ySt - ls.y * 0.42f), halftime_detail::WithA(kMuted, ra), pLbls[i]);
                sx -= pGap;
            }
        }
    };

    drawHalf(true);
    drawHalf(false);
}
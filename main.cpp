#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "hud_font_data.h"
#include "player_wipe.h"

#define LOG_TAG "libpwipe"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

// Set to false once verified in-game to restore 0% idle overhead & remove debug strip
static constexpr bool kDebugMode = true;

// Skip calling original Wipe_Draw so the game's default logo wipe is completely removed
static constexpr bool kHideDefaultWipe = true;

// Exact hook symbol observed in original libpwipe.so
static const char* kWipeDrawSym = "_Z9Wipe_DrawP4WIPE";

using WipeDraw_t = void (*)(void* wipe);
static WipeDraw_t g_origWipeDraw = nullptr;

using EglSwap_t = EGLBoolean (*)(EGLDisplay, EGLSurface);
static EglSwap_t g_origEglSwap = nullptr;
static EglSwap_t g_realEglSwap = nullptr;

// Verified live game lookup symbols from pwipe_syms.txt & pwipe_check2.txt
using GetLastScorer_t   = void* (*)();
using GetStatInt_t      = int (*)(const void* playerData);
using GetJerseyNum_t    = int (*)(const void* playerData);
using GetTeamByIndex_t  = const void* (*)(int index);

static GetLastScorer_t  g_getLastScorer  = nullptr;
static GetStatInt_t     g_getPts         = nullptr;
static GetStatInt_t     g_getReb         = nullptr;
static GetStatInt_t     g_getAst         = nullptr;
static GetJerseyNum_t   g_getJersey      = nullptr;
static GetTeamByIndex_t g_getTeamByIndex = nullptr;

static bool g_imguiInitialized = false;
static volatile bool g_hookedEgl    = false;
static volatile bool g_hookedWipe   = false;
static volatile bool g_foundScorer  = false;
static volatile bool g_foundStats   = false;
static volatile int  g_wipeCalls    = 0;
static volatile int  g_eglFrames    = 0;
static volatile bool g_didTestWipe  = false;
static volatile double g_lastWipeAt = -1.0;

// Cached live player snapshot for the current wipe burst
struct LiveScorerData {
    char firstName[32];
    char lastName[32];
    char teamName[48];
    char posNum[24];
    char portraitKey[64];
    char logoKey[32];
    int  pts;
    int  reb;
    int  ast;
    ImU32 accentColor;
    bool valid;
};

// Edge-detection state to split continuous per-frame Wipe_Draw calls into clean Intro & Outro bursts
static pthread_mutex_t g_wipeMutex = PTHREAD_MUTEX_INITIALIZER;
static bool           g_pendingTrigger   = false;
static int            g_pendingMode      = WIPE_MODE_INTRO_AND_CARD;
static LiveScorerData g_pendingData      = {};
static double         g_lastWipeCallSec  = -100.0;
static double         g_lastIntroStartSec = -100.0;

static char g_dbgScorer[96] = "NONE";

static double MonotonicNowSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

static bool IsPlausiblePtr(const void* p) {
    uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a >= 0x10000000ULL && a < 0x0000800000000000ULL && (a & 0x1) == 0;
}

// Safely reads a UTF-16LE or ASCII string pointer into uppercase ASCII buffer
static bool SafeReadUtf16Upper(const void* rawPtr, char* out, size_t outCap) {
    if (!IsPlausiblePtr(rawPtr) || outCap < 2) return false;
    const uint16_t* u16 = reinterpret_cast<const uint16_t*>(rawPtr);
    size_t n = 0;
    for (size_t i = 0; i < outCap - 1; ++i) {
        uint16_t ch = u16[i];
        if (ch == 0) break;
        if (ch < 32 || ch > 126) return false; // reject non-string garbage safely
        out[n++] = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    if (n < 2) return false;
    out[n] = '\0';
    return true;
}

// Builds lowercase filename key: e.g. "Jayson" + "Tatum" -> "jayson_tatum"
static void MakePortraitKey(const char* first, const char* last, char* out, size_t outCap) {
    size_t n = 0;
    auto pushClean = [&](const char* s) {
        for (; s && *s && n + 1 < outCap; ++s) {
            unsigned char c = static_cast<unsigned char>(*s);
            if (std::isalnum(c)) out[n++] = static_cast<char>(std::tolower(c));
        }
    };
    pushClean(first);
    if (n > 0 && last && last[0] && n + 1 < outCap) out[n++] = '_';
    pushClean(last);
    out[n] = '\0';
}

static const char* PositionLabel(uint64_t posCode) {
    switch (posCode & 0x7u) {
        case 0: return "PG";
        case 1: return "SG";
        case 2: return "SF";
        case 3: return "PF";
        case 4: return "C";
        default: return "G";
    }
}

static bool ReadPlayerDataSnapshot(const void* pd, LiveScorerData& out) {
    if (!IsPlausiblePtr(pd)) return false;

    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(pd);
    const void* lastPtr  = *reinterpret_cast<const void* const*>(bytes + 0x00);
    const void* firstPtr = *reinterpret_cast<const void* const*>(bytes + 0x08);

    char fn[32] = "";
    char ln[32] = "";
    bool okF = SafeReadUtf16Upper(firstPtr, fn, sizeof(fn));
    bool okL = SafeReadUtf16Upper(lastPtr,  ln, sizeof(ln));
    if (!okF && !okL) return false;

    std::strncpy(out.firstName, okF ? fn : "", sizeof(out.firstName) - 1);
    std::strncpy(out.lastName,  okL ? ln : "", sizeof(out.lastName)  - 1);

    int jersey = 0;
    if (g_getJersey) {
        jersey = g_getJersey(pd);
        if (jersey < 0 || jersey > 99) jersey = 0;
    } else {
        uint64_t raw2c = 0;
        std::memcpy(&raw2c, bytes + 0x2c, sizeof(raw2c));
        jersey = static_cast<int>((raw2c >> 45) & 0x7Fu);
    }

    uint64_t raw58 = *reinterpret_cast<const uint64_t*>(bytes + 0x58);
    const char* pos = PositionLabel((raw58 >> 8) & 0x7u);
    std::snprintf(out.posNum, sizeof(out.posNum), "%s | #%d", pos, jersey);

    out.pts = g_getPts ? g_getPts(pd) : 0;
    out.reb = g_getReb ? g_getReb(pd) : 0;
    out.ast = g_getAst ? g_getAst(pd) : 0;
    if (out.pts < 0 || out.pts > 200) out.pts = 0;
    if (out.reb < 0 || out.reb > 100) out.reb = 0;
    if (out.ast < 0 || out.ast > 100) out.ast = 0;

    MakePortraitKey(out.firstName, out.lastName, out.portraitKey, sizeof(out.portraitKey));
    std::strncpy(out.teamName, "HIGHLIGHT REPLAY", sizeof(out.teamName) - 1);
    std::strncpy(out.logoKey,  "default",          sizeof(out.logoKey)  - 1);
    out.accentColor = IM_COL32(0, 230, 118, 255);
    out.valid = true;
    return true;
}

static LiveScorerData CaptureLastScorer() {
    LiveScorerData data{};
    std::strncpy(data.firstName,   "PLAYER",           sizeof(data.firstName)   - 1);
    std::strncpy(data.lastName,    "HIGHLIGHT",        sizeof(data.lastName)    - 1);
    std::strncpy(data.teamName,    "HIGHLIGHT REPLAY", sizeof(data.teamName)    - 1);
    std::strncpy(data.posNum,      "POS | #0",         sizeof(data.posNum)      - 1);
    std::strncpy(data.portraitKey, "default",          sizeof(data.portraitKey) - 1);
    std::strncpy(data.logoKey,     "default",          sizeof(data.logoKey)     - 1);
    data.accentColor = IM_COL32(0, 230, 118, 255);

    if (!g_getLastScorer) return data;
    void* scorer = g_getLastScorer();
    if (!IsPlausiblePtr(scorer)) {
        std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "NULL");
        return data;
    }

    // 1) Try scorer directly as PLAYERDATA*
    if (ReadPlayerDataSnapshot(scorer, data)) {
        std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "DIRECT %s %s %d/%d/%d",
                      data.firstName, data.lastName, data.pts, data.reb, data.ast);
        return data;
    }

    // 2) If EVT_GetLastScorer returns AI_NBA_ACTOR*/AI_PLAYER*, check common pointer fields safely
    const uintptr_t base = reinterpret_cast<uintptr_t>(scorer);
    const size_t offsets[] = { 0x0, 0x8, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50 };
    for (size_t off : offsets) {
        const void* cand = *reinterpret_cast<const void* const*>(base + off);
        if (ReadPlayerDataSnapshot(cand, data)) {
            std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "OFF+0x%zx %s %s %d/%d/%d",
                          off, data.firstName, data.lastName, data.pts, data.reb, data.ast);
            return data;
        }
    }

    std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "RAW=%p (no match)", scorer);
    return data;
}

static EGLBoolean hooked_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface);

static EGLBoolean CallNextSwap(EGLDisplay dpy, EGLSurface surface) {
    if (g_origEglSwap && g_origEglSwap != reinterpret_cast<EglSwap_t>(&hooked_eglSwapBuffers)) {
        return g_origEglSwap(dpy, surface);
    }
    if (!g_realEglSwap) {
        void* egl = dlopen("libEGL.so", RTLD_LAZY);
        if (egl) g_realEglSwap = reinterpret_cast<EglSwap_t>(dlsym(egl, "eglSwapBuffers"));
    }
    return g_realEglSwap ? g_realEglSwap(dpy, surface) : EGL_FALSE;
}

static void InitImGui(int width, int height) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));

    ImFontConfig fontCfg;
    fontCfg.FontDataOwnedByAtlas = false;
    fontCfg.OversampleH = 2;
    fontCfg.OversampleV = 2;

    ImFont* hudFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_hudFontData),
        static_cast<int>(g_hudFontDataSize),
        32.0f,
        &fontCfg
    );
    if (hudFont) io.FontDefault = hudFont;
    else io.Fonts->AddFontDefault();

    ImGui::StyleColorsDark();
    ImGui_ImplOpenGL3_Init("#version 300 es");

    g_imguiInitialized = true;
    LOGI("lightweight libpwipe initialized (%dx%d)", width, height);
}

static void hooked_WipeDraw(void* wipe) {
    g_wipeCalls = g_wipeCalls + 1;
    const double t = MonotonicNowSec();

    pthread_mutex_lock(&g_wipeMutex);
    const double gap = t - g_lastWipeCallSec;
    g_lastWipeCallSec = t;

    // Trigger ONLY on the leading edge of a wipe burst (gap > 0.60s)
    if (gap > 0.60) {
        const double sinceIntro = t - g_lastIntroStartSec;
        if (sinceIntro > 1.8 && sinceIntro < 12.0) {
            // Second wipe within the replay window -> OUTRO Team Crest (keeps same player/team)
            g_pendingMode = WIPE_MODE_OUTRO_CREST;
        } else {
            // Fresh highlight replay -> INTRO Team Crest -> Player Info card
            g_pendingMode = WIPE_MODE_INTRO_AND_CARD;
            g_lastIntroStartSec = t;
            g_pendingData = CaptureLastScorer();
        }
        g_pendingTrigger = true;
    }
    pthread_mutex_unlock(&g_wipeMutex);

    // Completely suppress the default 2K / team logo wipe underneath
    if (!kHideDefaultWipe && g_origWipeDraw) {
        g_origWipeDraw(wipe);
    }
}

static void DrawDebugBar(double now) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font   = ImGui::GetFont();
    const float sh = ImGui::GetIO().DisplaySize.y;
    const float scale = std::clamp(sh / 720.0f, 0.70f, 2.0f);

    char buf[256];
    std::snprintf(buf, sizeof(buf),
        "PWipe | EGL:%s Wipe:%s Sc:%s St:%s | Calls:%d | %s",
        g_hookedEgl ? "OK" : "NO",
        g_hookedWipe ? "OK" : "NO",
        g_foundScorer ? "OK" : "NO",
        g_foundStats ? "OK" : "NO",
        static_cast<int>(g_wipeCalls),
        g_dbgScorer
    );

    const float fs = 15.0f * scale;
    ImVec2 sz = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, buf);
    const float x = 14.0f * scale;
    const float y = sh - sz.y - 14.0f * scale;
    dl->AddRectFilled(
        ImVec2(x - 6.0f * scale, y - 4.0f * scale),
        ImVec2(x + sz.x + 8.0f * scale, y + sz.y + 4.0f * scale),
        IM_COL32(0, 0, 0, 190),
        4.0f * scale
    );
    dl->AddText(font, fs, ImVec2(x, y), IM_COL32(0, 230, 118, 255), buf);
}

static EGLBoolean hooked_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    static thread_local bool t_inSwap = false;
    if (t_inSwap) {
        if (!g_realEglSwap) {
            void* egl = dlopen("libEGL.so", RTLD_LAZY);
            if (egl) g_realEglSwap = reinterpret_cast<EglSwap_t>(dlsym(egl, "eglSwapBuffers"));
        }
        return g_realEglSwap ? g_realEglSwap(dpy, surface) : EGL_FALSE;
    }
    t_inSwap = true;
    g_eglFrames = g_eglFrames + 1;

    pthread_mutex_lock(&g_wipeMutex);
    bool           doTrigger = g_pendingTrigger;
    int            mode      = g_pendingMode;
    LiveScorerData snap      = g_pendingData;
    g_pendingTrigger = false;
    pthread_mutex_unlock(&g_wipeMutex);

    // Fast path when debug mode is off: skip ImGui completely when idle (0% FPS overhead)
    if (!kDebugMode && !doTrigger && !g_wipe.active) {
        EGLBoolean ok = CallNextSwap(dpy, surface);
        t_inSwap = false;
        return ok;
    }

    EGLint w = 0, h = 0;
    eglQuerySurface(dpy, surface, EGL_WIDTH, &w);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &h);

    if (w > 0 && h > 0) {
        if (!g_imguiInitialized) InitImGui(w, h);

        ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();

        const double now = ImGui::GetTime();

        if (doTrigger) {
            g_lastWipeAt = now;
            const double dur = (mode == WIPE_MODE_OUTRO_CREST) ? 0.95 : 2.20;
            Wipe_Trigger(
                static_cast<WipeMode>(mode),
                snap.firstName,
                snap.lastName,
                snap.teamName,
                snap.posNum,
                snap.pts,
                snap.reb,
                snap.ast,
                snap.portraitKey,
                snap.logoKey,
                snap.accentColor,
                dur
            );
        }

        Wipe_Draw();
        if (kDebugMode) DrawDebugBar(now);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    EGLBoolean ok = CallNextSwap(dpy, surface);
    t_inSwap = false;
    return ok;
}

static bool PatchGotSlot(void** slot, void* newFn, void** origOut, uintptr_t page) {
    if (*slot == newFn) return false;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(page - 1));
    if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0) return false;
    if (origOut && *origOut == nullptr && *slot != newFn) *origOut = *slot;
    __atomic_store_n(slot, newFn, __ATOMIC_SEQ_CST);
    mprotect(start, page, PROT_READ);
    return true;
}

static int PatchLibrary(dl_phdr_info* info, size_t, void* self) {
    const ElfW(Addr) base = info->dlpi_addr;
    if (reinterpret_cast<void*>(base) == self || !info->dlpi_name ||
        std::strncmp(info->dlpi_name, "/data/", 6) != 0) return 0;

    if (!g_foundScorer && std::strstr(info->dlpi_name, "libnba2k20")) {
        void* h = dlopen(info->dlpi_name, RTLD_NOLOAD);
        if (h) {
            g_getLastScorer  = reinterpret_cast<GetLastScorer_t>(dlsym(h, "_Z17EVT_GetLastScorerv"));
            g_getPts         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z40BoxScoreMenu_InGame_GetPlayerTotalPointsPK10PLAYERDATA"));
            g_getReb         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z37BoxScoreMenu_InGame_GetPlayerReboundsPK10PLAYERDATA"));
            g_getAst         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z36BoxScoreMenu_InGame_GetPlayerAssistsPK10PLAYERDATA"));
            g_getJersey      = reinterpret_cast<GetJerseyNum_t>(dlsym(h, "_Z26PlayerData_GetJerseyNumberPK10PLAYERDATA"));
            g_getTeamByIndex = reinterpret_cast<GetTeamByIndex_t>(dlsym(h, "_Z27GameMode_GetTeamDataByIndexi"));
            g_foundScorer    = (g_getLastScorer != nullptr);
            g_foundStats     = (g_getPts && g_getReb && g_getAst);
            LOGI("resolved scorer=%d stats=%d jersey=%d", g_foundScorer ? 1 : 0, g_foundStats ? 1 : 0, g_getJersey ? 1 : 0);
        }
    }

    const ElfW(Dyn)* dyn = nullptr;
    for (int i = 0; i < info->dlpi_phnum; ++i)
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC)
            dyn = reinterpret_cast<const ElfW(Dyn)*>(base + info->dlpi_phdr[i].p_vaddr);
    if (!dyn) return 0;

    const char* strtab = nullptr;
    const ElfW(Sym)* symtab = nullptr;
    const ElfW(Rela)* plt = nullptr;
    size_t pltSize = 0;
    for (; dyn->d_tag != DT_NULL; ++dyn) {
        if (dyn->d_tag == DT_STRTAB)   strtab = reinterpret_cast<const char*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_SYMTAB)   symtab = reinterpret_cast<const ElfW(Sym)*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_JMPREL)   plt = reinterpret_cast<const ElfW(Rela)*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_PLTRELSZ) pltSize = dyn->d_un.d_val;
    }
    if (!strtab || !symtab || !plt) return 0;

    const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    for (size_t i = 0; i < pltSize / sizeof(ElfW(Rela)); ++i) {
        const char* name = strtab + symtab[ELF64_R_SYM(plt[i].r_info)].st_name;
        void** slot = reinterpret_cast<void**>(base + plt[i].r_offset);

        if (std::strcmp(name, "eglSwapBuffers") == 0 && std::strstr(info->dlpi_name, "libnba2k20")) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_eglSwapBuffers), reinterpret_cast<void**>(&g_origEglSwap), page)) {
                g_hookedEgl = true;
                LOGI("hooked eglSwapBuffers in %s", info->dlpi_name);
            }
        } else if (std::strcmp(name, kWipeDrawSym) == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_WipeDraw),
                             reinterpret_cast<void**>(&g_origWipeDraw), page)) {
                g_hookedWipe = true;
                LOGI("hooked Wipe_Draw in %s", info->dlpi_name);
            }
        }
    }
    return 0;
}

static void* HookThread(void*) {
    Dl_info me{};
    if (!dladdr(reinterpret_cast<void*>(&HookThread), &me)) return nullptr;
    sleep(2);
    for (int i = 0; i < 120; ++i) {
        dl_iterate_phdr(PatchLibrary, me.dli_fbase);
        if (g_hookedEgl && g_hookedWipe && i >= 10) break;
        sleep(1);
    }
    return nullptr;
}

__attribute__((constructor))
static void libpwipe_init() {
    LOGI("lightweight libpwipe loaded (debug=%d, hideDefault=%d)", kDebugMode ? 1 : 0, kHideDefaultWipe ? 1 : 0);
    pthread_t t;
    if (pthread_create(&t, nullptr, HookThread, nullptr) == 0) pthread_detach(t);
}
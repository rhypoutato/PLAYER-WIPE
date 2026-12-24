#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

// Exact hook symbol observed in original libpwipe.so
static const char* kWipeDrawSym = "_Z9Wipe_DrawP4WIPE";

using WipeDraw_t = void (*)(void* wipe);
static WipeDraw_t g_origWipeDraw = nullptr;

using EglSwap_t = EGLBoolean (*)(EGLDisplay, EGLSurface);
static EglSwap_t g_origEglSwap = nullptr;
static EglSwap_t g_realEglSwap = nullptr;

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

// Optional game lookup symbol observed in original libpwipe.so (resolved safely via dlsym)
using GetLastScorer_t = void* (*)();
static GetLastScorer_t g_getLastScorer = nullptr;

static bool g_imguiInitialized = false;
static volatile bool g_hookedEgl    = false;
static volatile bool g_hookedWipe   = false;
static volatile bool g_foundScorer  = false;
static volatile int  g_wipeCalls    = 0;
static volatile int  g_eglFrames    = 0;
static volatile bool g_didTestWipe  = false;
static volatile double g_lastWipeAt = -1.0;

static pthread_mutex_t g_wipeMutex = PTHREAD_MUTEX_INITIALIZER;
static bool g_pendingTrigger = false;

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
    pthread_mutex_lock(&g_wipeMutex);
    g_pendingTrigger = true;
    pthread_mutex_unlock(&g_wipeMutex);

    if (g_origWipeDraw) g_origWipeDraw(wipe);
}

static void DrawDebugBar(double now) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font   = ImGui::GetFont();
    const float sh = ImGui::GetIO().DisplaySize.y;
    const float scale = std::clamp(sh / 720.0f, 0.70f, 2.0f);

    char buf[192];
    if (g_lastWipeAt >= 0.0) {
        std::snprintf(buf, sizeof(buf),
            "PWipe DBG | EGL:%s | WipeHook:%s | Scorer:%s | Calls:%d | Last:%.1fs ago",
            g_hookedEgl ? "OK" : "NO",
            g_hookedWipe ? "OK" : "NO",
            g_foundScorer ? "OK" : "NO",
            static_cast<int>(g_wipeCalls),
            now - g_lastWipeAt
        );
    } else {
        std::snprintf(buf, sizeof(buf),
            "PWipe DBG | EGL:%s | WipeHook:%s | Scorer:%s | Calls:%d | Last:NONE",
            g_hookedEgl ? "OK" : "NO",
            g_hookedWipe ? "OK" : "NO",
            g_foundScorer ? "OK" : "NO",
            static_cast<int>(g_wipeCalls)
        );
    }

    const float fs = 16.0f * scale;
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
    bool doTrigger = g_pendingTrigger;
    g_pendingTrigger = false;
    pthread_mutex_unlock(&g_wipeMutex);

    // Fast path when debug mode is off: skip ImGui completely when idle (0% FPS overhead)
    if (!kDebugMode && !doTrigger && !g_wipe.active) {
        { EGLBoolean ok = CallNextSwap(dpy, surface); t_inSwap = false; return ok; }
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

        // One-time startup preview in debug mode so you can immediately verify rendering & layout
        if (kDebugMode && !g_didTestWipe && g_eglFrames > 90) {
            g_didTestWipe = true;
            g_lastWipeAt = now;
            Wipe_Trigger(
                "JAYSON",
                "TATUM",
                "BOSTON CELTICS",
                "SF | #0",
                6, 0, 0,
                "default",
                "default",
                IM_COL32(0, 230, 118, 255),
                2.80
            );
        }

        if (doTrigger) {
            g_lastWipeAt = now;
            Wipe_Trigger(
                "PLAYER",
                "HIGHLIGHT",
                "TEAM NAME",
                "POS | #0",
                0, 0, 0,
                "default",
                "default",
                IM_COL32(0, 230, 118, 255),
                2.20
            );
        }

        Wipe_Draw();
        if (kDebugMode) DrawDebugBar(now);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    { EGLBoolean ok = CallNextSwap(dpy, surface); t_inSwap = false; return ok; }
}

static bool PatchGotSlot(void** slot, void* newFn, void** origOut, uintptr_t page) {
    if (*slot == newFn) return false;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(page - 1));
    if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0) return false;
    if (origOut && *origOut == nullptr && *slot != newFn) *origOut = *slot;
    __atomic_store_n(slot, newFn, __ATOMIC_SEQ_CST);
    mprotect(start, page, PROT_READ); // restore read-only protection cleanly
    return true;
}

static int PatchLibrary(dl_phdr_info* info, size_t, void* self) {
    const ElfW(Addr) base = info->dlpi_addr;
    if (reinterpret_cast<void*>(base) == self || !info->dlpi_name ||
        std::strncmp(info->dlpi_name, "/data/", 6) != 0) return 0;

    if (!g_getLastScorer && std::strstr(info->dlpi_name, "libnba2k20")) {
        void* h = dlopen(info->dlpi_name, RTLD_NOLOAD);
        if (h) {
            g_getLastScorer = reinterpret_cast<GetLastScorer_t>(dlsym(h, "_Z17EVT_GetLastScorerv"));
            if (g_getLastScorer) {
                g_foundScorer = true;
                LOGI("resolved EVT_GetLastScorer");
            }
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

// Exits immediately once both hooks are installed (low CPU overhead)
static void* HookThread(void*) {
    Dl_info me{};
    if (!dladdr(reinterpret_cast<void*>(&HookThread), &me)) return nullptr;
    // Wait briefly so libshot.so hooks first, then chain cleanly on top of it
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
    LOGI("lightweight libpwipe loaded (debug=%d)", kDebugMode ? 1 : 0);
    pthread_t t;
    if (pthread_create(&t, nullptr, HookThread, nullptr) == 0) pthread_detach(t);
}
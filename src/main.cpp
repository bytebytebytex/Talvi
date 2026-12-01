// Запуск: окно, рендер и главный цикл.
#include "app.hpp"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

// Две копии программы затирали бы данные друг друга.
static bool onlyInstance(const std::string &dir) {
#ifdef _WIN32
    (void)dir;
    CreateMutexW(nullptr, TRUE, L"Local\\TalviMessenger.Instance");
    return GetLastError() != ERROR_ALREADY_EXISTS;
#else
    int fd = ::open((dir + "lock").c_str(), O_CREAT | O_RDWR, 0600);
    return fd < 0 || flock(fd, LOCK_EX | LOCK_NB) == 0;
#endif
}

static void fail(const std::string &message) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, APP_NAME, message.c_str(), nullptr);
    SDL_Log("%s", message.c_str());
}

int main(int, char **) {
    SDL_SetAppMetadata("Talvi", APP_VERSION, "local.talvi.messenger");
    if (!SDL_Init(SDL_INIT_VIDEO)) { fail(std::string("Не запустилась графика: ") + SDL_GetError()); return 1; }

    std::string dataDir;
    if (const char *custom = SDL_getenv("TALVI_DATA")) {
        dataDir = std::string(custom) + "/";
        SDL_CreateDirectory(dataDir.c_str());
    } else if (char *pref = SDL_GetPrefPath("Talvi", "Talvi")) {
        dataDir = pref;
        SDL_free(pref);
    }
    if (dataDir.empty()) { fail("Не нашлась папка для данных"); return 1; }
    if (!onlyInstance(dataDir)) { fail("Talvi уже запущен."); return 1; }

    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale <= 0) scale = 1;
    int w = (int)(1180 * scale), h = (int)(760 * scale);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        w = std::min(w, usable.w - 40);
        h = std::min(h, usable.h - 60);
    }
    SDL_Window *window = SDL_CreateWindow(APP_NAME, w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer) { fail(std::string("Не получилось открыть окно: ") + SDL_GetError()); return 1; }
    bool vsync = SDL_SetRenderVSync(renderer, 1);
    SDL_SetWindowMinimumSize(window, std::min(w, (int)(820 * scale)), std::min(h, (int)(580 * scale)));
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    const char *base = SDL_GetBasePath();
    std::string assetDir = base ? base : "";
    if (SDL_Surface *iconImage = SDL_LoadBMP((assetDir + "icon.bmp").c_str())) {
        SDL_SetWindowIcon(window, iconImage);
        SDL_DestroySurface(iconImage);
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigErrorRecoveryEnableAssert = false;
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    App app;
    std::string error;
    if (!app.init(dataDir, assetDir, error)) { fail(error); return 1; }
    SDL_ShowWindow(window);

    bool running = true;
    int extraFrames = 3;
    while (running) {
        SDL_Event e;
        bool minimized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0;
        int timeout = 0;
        if (minimized) timeout = 250;
        else if (extraFrames <= 0 && !G.busy) timeout = G.ambient ? 50 : 200;
        // дождавшееся событие обрабатываем сразу, затем всё остальное из очереди
        bool have = timeout ? SDL_WaitEventTimeout(&e, timeout) : SDL_PollEvent(&e);
        for (; have; have = SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            extraFrames = 4;
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(window)) running = false;
        }
        if (extraFrames > 0) extraFrames--;
        Uint64 started = SDL_GetTicks();

        float density = SDL_GetWindowPixelDensity(window), display = SDL_GetWindowDisplayScale(window);
        G.s = std::clamp(display / (density > 0 ? density : 1.0f), 0.75f, 4.0f);

        app.beforeFrame();
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        app.frame();
        ImGui::Render();
        if (!minimized) {
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            SDL_RenderPresent(renderer);
        }
        Uint64 spent = SDL_GetTicks() - started;
        if (!vsync && spent < 14) SDL_Delay((Uint32)(14 - spent));
    }

    app.shutdown();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

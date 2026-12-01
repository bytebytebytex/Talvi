// Автопроверка интерфейса: «нажимает» кнопки настоящей программы без экрана и сохраняет снимки.
#include "app.hpp"
#include "imgui_impl_sdlrenderer3.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static SDL_Renderer *renderer;
static App *app;
static std::string assets, out;
static int width = 1180, height = 760;
static int failures = 0;
static bool draw = false;   // рисуем пиксели только для снимков — так быстрее

static void step(int n = 1) {
    for (int i = 0; i < n; i++) {
        ImGuiIO &io = ImGui::GetIO();
        app->beforeFrame();
        ImGui_ImplSDLRenderer3_NewFrame();
        io.DisplaySize = ImVec2((float)width, (float)height);
        io.DeltaTime = 1.0f / 30;
        ImGui::NewFrame();
        app->frame();
        ImGui::Render();
        if (draw) {
            SDL_SetRenderDrawColor(renderer, 255, 0, 255, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        } else if (ImGui::GetDrawData()->Textures) {
            for (ImTextureData *t : *ImGui::GetDrawData()->Textures)
                if (t->Status != ImTextureStatus_OK) ImGui_ImplSDLRenderer3_UpdateTexture(t);
        }
    }
}
static void shot(const char *name) {
    draw = true;
    step(1);
    draw = false;
    SDL_Surface *s = SDL_RenderReadPixels(renderer, nullptr);
    if (s) { SDL_SavePNG(s, (out + name + ".png").c_str()); SDL_DestroySurface(s); }
}
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); failures++; shot(("fail-" + std::to_string(__LINE__)).c_str()); } } while (0)

static bool locate(const std::string &name, ImVec2 &at) {
    for (int i = 0; i < 40; i++) {
        step(1);
        auto it = G.marks.find(name);
        if (it != G.marks.end()) {
            step(14); // дождаться конца анимации
            it = G.marks.find(name);
            if (it == G.marks.end()) return false;
            at = it->second.GetCenter();
            return true;
        }
    }
    return false;
}
static void clickAt(ImVec2 p, int button = 0) {
    ImGuiIO &io = ImGui::GetIO();
    io.AddMousePosEvent(p.x, p.y);
    step(3);
    io.AddMouseButtonEvent(button, true);
    step(2);
    io.AddMouseButtonEvent(button, false);
    step(3);
}
static void click(const std::string &name, int button = 0) {
    ImVec2 p;
    if (!locate(name, p)) { std::printf("FAIL: нет элемента %s\n", name.c_str()); failures++; shot(("missing-" + std::to_string(failures)).c_str()); return; }
    step(12); // чтобы два клика подряд не стали двойным
    clickAt(p, button);
}
static void type(const char *s) { ImGui::GetIO().AddInputCharactersUTF8(s); step(4); }
static void key(ImGuiKey k, ImGuiKey mod = ImGuiKey_None) {
    ImGuiIO &io = ImGui::GetIO();
    if (mod != ImGuiKey_None) io.AddKeyEvent(mod, true);
    io.AddKeyEvent(k, true);
    step(2);
    io.AddKeyEvent(k, false);
    if (mod != ImGuiKey_None) io.AddKeyEvent(mod, false);
    step(3);
}
static void say(const char *s) { type(s); key(ImGuiKey_Enter); }
static int countMessages(int64_t chat) {
    int n = 0;
    for (int i = 0; i < app->db->msg_count; i++) if (app->db->msgs[i].chat == chat) n++;
    return n;
}
static const tv_msg *last(int64_t chat) { return tv_last_msg(app->db, chat); }
static bool is(const tv_msg *m, const char *s) { return m && !std::strcmp(m->text, s); }

static void start() {
    app = new App();
    std::string error;
    if (!app->init(out + "data/", assets, error)) { std::printf("init: %s\n", error.c_str()); std::exit(1); }
    step(30);
}
static void stop() { app->shutdown(); delete app; app = nullptr; ImGui::ClearActiveID(); G.anim.clear(); }

static void registerUser(const char *email, const char *name, const char *pass) {
    click("auth.tab.register");
    click("auth.email"); type(email);
    click("auth.name"); type(name);
    click("auth.pass"); type(pass);
    click("auth.submit");
    step(20);
}
static void login(const char *email, const char *pass) {
    click("auth.tab.login");
    click("auth.email"); key(ImGuiKey_A, ImGuiMod_Ctrl); type(email);
    click("auth.pass"); say(pass);
    step(20);
}
static void logoutUi() { click("side.menu"); click("drawer.logout"); step(20); }

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IOLBF, 0);
    if (argc < 3) return 2;
    assets = argv[1];
    out = argv[2];
    SDL_Init(SDL_INIT_VIDEO);
    SDL_CreateDirectory(out.c_str());
    SDL_CreateDirectory((out + "data").c_str());
    for (const char *f : {"data/talvi.db", "data/talvi.db.bak", "data/talvi.db.tmp"}) SDL_RemovePath((out + f).c_str());
    SDL_Window *window = SDL_CreateWindow("test", width, height, 0);
    renderer = SDL_CreateRenderer(window, "software");
    if (!renderer) { std::printf("renderer: %s\n", SDL_GetError()); return 1; }
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui_ImplSDLRenderer3_Init(renderer);
    io.AddFocusEvent(true);
    start();

    // регистрация
    CHECK(app->me == 0);
    shot("01-register");
    registerUser("не почта", "Аня", "secret1");
    CHECK(app->me == 0);
    shot("02-register-error");
    click("auth.email"); key(ImGuiKey_A, ImGuiMod_Ctrl); type("anna@mail.ru");
    click("auth.submit"); step(20);
    CHECK(app->me > 0);
    int64_t anna = app->me;
    shot("03-empty");

    // помощник
    click("chat:Помощник");
    int64_t bot = app->chat;
    say("помощь");
    shot("04-typing");
    step(60);
    CHECK(countMessages(bot) == 3);
    say("посчитай (2+3)*4");
    step(60);
    CHECK(is(last(bot), "Получается 20"));

    logoutUi();
    CHECK(app->me == 0);
    registerUser("boris@mail.ru", "Борис Петров", "secret2");
    CHECK(app->me > 0);
    int64_t boris = app->me;
    logoutUi();
    registerUser("kate@mail.ru", "Катя", "secret3");
    CHECK(app->me > 0);
    logoutUi();
    step(20);
    shot("05-login");
    login("anna@mail.ru", "wrong-password");
    CHECK(app->me == 0);
    login("anna@mail.ru", "secret1");
    CHECK(app->me == anna);

    // личный чат
    click("side.new");
    shot("06-newchat");
    click("user:boris@mail.ru");
    step(20);
    int64_t direct = app->chat;
    CHECK(direct > 0 && direct != bot);
    say("Привет! Это новый мессенджер");
    CHECK(is(last(direct), "Привет! Это новый мессенджер"));
    type("Первая строка");
    key(ImGuiKey_Enter, ImGuiMod_Shift);
    say("вторая строка");
    CHECK(is(last(direct), "Первая строка\nвторая строка"));
    // черновик переживает переключение чата и Esc в поле
    type("недописанное");
    click("chat:Помощник");
    step(10);
    shot("07-draft");
    click("chat:Борис Петров");
    step(10);
    say("!");
    CHECK(is(last(direct), "недописанное!"));

    // группа
    click("side.new");
    click("newchat.group");
    click("newchat.name"); type("Выходные");
    click("user:boris@mail.ru");
    click("user:kate@mail.ru");
    shot("08-group-create");
    click("newchat.create");
    step(20);
    int64_t group = app->chat;
    CHECK(tv_find_chat(app->db, group) && tv_find_chat(app->db, group)->member_count == 3);
    say("Кто идёт гулять в субботу?");

    // Борис отвечает
    logoutUi();
    login("boris@mail.ru", "secret2");
    CHECK(app->me == boris);
    CHECK(tv_unread(app->db, group, boris) == 1);
    step(20);
    shot("09-unread");
    click("chat:Выходные");
    step(20);
    CHECK(tv_unread(app->db, group, boris) == 0);
    int64_t question = last(group)->id;
    click("msg:" + std::to_string((long long)question), 1);
    shot("10-menu");
    click("menu.reply");
    say("Я иду! Погода обещает быть хорошей");
    CHECK(last(group)->reply_to == question);
    {
        ImVec2 p;
        CHECK(locate("msg:" + std::to_string((long long)question), p));
        step(20);
        clickAt(p); clickAt(p);
        step(20);
        CHECK(tv_find_msg(app->db, question)->like_count == 1);
    }
    click("chat:Аня");
    step(20);
    say("Привет, Аня! Выглядит здорово");

    // правка и удаление
    logoutUi();
    login("anna@mail.ru", "secret1");
    click("chat:Выходные");
    step(10);
    say("Отлично, встречаемся в 12 у фонтана. Возьмите что-нибудь перекусить, а чай и пледы за мной.");
    say("опечтка");
    key(ImGuiKey_UpArrow);
    key(ImGuiKey_A, ImGuiMod_Ctrl);
    shot("11-editing");
    say("опечатка исправлена");
    CHECK(is(last(group), "опечатка исправлена") && last(group)->edited);
    int64_t extra = last(group)->id;
    click("msg:" + std::to_string((long long)extra), 1);
    click("menu.delete");
    shot("12-confirm");
    click("confirm.ok");
    step(20);
    CHECK(!tv_find_msg(app->db, extra));
    CHECK(app->overlay == Overlay::None);
    shot("13-group");
    // в покое открытый чат не должен без конца перерисовываться
    step(180);
    CHECK(!G.busy && !G.ambient);

    click("head.pin");
    CHECK(tv_find_member(tv_find_chat(app->db, group), anna)->pinned);

    // поиск
    key(ImGuiKey_F, ImGuiMod_Ctrl);
    type("фонтана");
    step(20);
    shot("14-chat-search");
    key(ImGuiKey_Escape);
    click("side.search"); type("погода");
    step(20);
    shot("15-search");
    click("side.clear");

    click("chat:Борис Петров");
    step(30);
    shot("16-direct");

    // настройки, темы, шрифты
    click("side.menu");
    shot("17-drawer");
    click("drawer.themes");
    step(20);
    shot("18-settings");
    click("theme.midnight");
    CHECK(app->set.theme == "midnight");
    click("settings.close");
    step(40);
    shot("19-midnight");
    for (const char *id : {"graphite", "forest", "peach", "lavender", "coffee", "black"}) {
        app->set.theme = id;
        step(60);
        shot((std::string("theme-") + id).c_str());
    }
    app->set.theme = "snow";
    step(40);

    key(ImGuiKey_K, ImGuiMod_Ctrl);
    CHECK(app->overlay == Overlay::Palette);
    type("кофе");
    shot("20-palette");
    key(ImGuiKey_Enter);
    step(40);
    CHECK(app->set.theme == "coffee" && app->overlay == Overlay::None);

    click("side.menu"); click("drawer.themes"); step(20);
    {
        ImVec2 center(width / 2.0f, height / 2.0f);
        io.AddMousePosEvent(center.x, center.y);
        step(3);
        for (int i = 0; i < 5; i++) { io.AddMouseWheelEvent(0, -1); step(4); }
        step(20);
        shot("21-settings-fonts");
    }
    click("font.Bitter");
    CHECK(app->set.font == "Bitter");
    for (int i = 0; i < 12; i++) { io.AddMouseWheelEvent(0, -1); step(3); }
    step(20);
    shot("22-settings-preview");
    click("settings.tab.chats"); step(10); shot("23-settings-chats");
    click("settings.tab.profile"); step(10); shot("24-settings-profile");
    click("settings.tab.privacy"); step(10); shot("25-settings-privacy");
    key(ImGuiKey_Escape);
    step(30);
    CHECK(app->overlay == Overlay::None);
    shot("26-bitter");

    key(ImGuiKey_B, ImGuiMod_Ctrl);
    CHECK(app->set.privacy);
    step(20);
    shot("27-privacy");
    key(ImGuiKey_B, ImGuiMod_Ctrl);

    key(ImGuiKey_L, ImGuiMod_Ctrl);
    CHECK(app->locked);
    step(30);
    shot("28-lock");
    say("nope");
    CHECK(app->locked);
    step(10);
    say("secret1");
    CHECK(!app->locked);

    // секретная тема
    click("side.menu"); click("drawer.about");
    for (int i = 0; i < 7; i++) click("about.version");
    CHECK(app->set.secret && app->set.theme == "parchment");
    step(25);
    shot("29-secret");
    click("about.close");
    step(150);
    shot("30-parchment");

    // всё сохраняется между запусками
    int total = app->db->msg_count;
    type("черновик на завтра");
    stop();
    start();
    CHECK(app->me == anna);
    CHECK(app->db->msg_count == total);
    CHECK(app->set.theme == "parchment" && app->set.font == "Bitter");
    CHECK(!std::strcmp(tv_find_member(tv_find_chat(app->db, direct), anna)->draft, "черновик на завтра"));

    // повреждённый файл: восстановление из копии
    stop();
    SDL_SaveFile((out + "data/talvi.db").c_str(), "junk", 4);
    start();
    CHECK(app->db->user_count == 3 && app->db->msg_count > 0);
    shot("31-restored");

    // маленькое окно и крупный масштаб
    app->set.theme = "snow"; app->set.font = "Inter";
    width = 820; height = 580;
    SDL_SetWindowSize(window, width, height);
    if (app->me) { click("chat:Выходные"); step(40); shot("32-small"); click("side.menu"); click("drawer.themes"); step(30); shot("33-small-settings"); key(ImGuiKey_Escape); step(20); }
    G.s = 1.5f; width = 1650; height = 1050;
    SDL_SetWindowSize(window, width, height);
    step(60);
    shot("34-scale150");

    // много сообщений
    if (app->me && app->chat) {
        for (int i = 0; i < 3000; i++) tv_send(app->db, app->chat, app->me, ("Сообщение номер " + std::to_string(i)).c_str(), 0, 1790000000 + i);
        Uint64 t0 = SDL_GetTicks();
        step(30);
        std::printf("3000 сообщений: расчёт кадра %.1f мс (без отрисовки)\n", (SDL_GetTicks() - t0) / 30.0);
        shot("35-many");
    }

    stop();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    SDL_Quit();
    std::printf(failures ? "ui: %d проверок не прошло\n" : "ui: all checks passed\n", failures);
    return failures ? 1 : 0;
}

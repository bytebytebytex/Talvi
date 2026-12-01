// Состояние, сохранение на диск, действия и общий кадр.
#include "app.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <random>
#include <sstream>

void randomBytes(uint8_t *out, size_t n) {
    static std::random_device rd;
    for (size_t i = 0; i < n; i++) out[i] = (uint8_t)(rd() & 255);
}

static std::tm localTime(int64_t t) {
    std::time_t v = (std::time_t)t;
    std::tm r{};
#ifdef _WIN32
    localtime_s(&r, &v);
#else
    localtime_r(&v, &r);
#endif
    return r;
}
std::string timeShort(int64_t t) {
    std::tm m = localTime(t);
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d", m.tm_hour, m.tm_min);
    return b;
}
bool sameDay(int64_t a, int64_t b) {
    std::tm x = localTime(a), y = localTime(b);
    return x.tm_year == y.tm_year && x.tm_yday == y.tm_yday;
}
std::string dayLabel(int64_t t) {
    static const char *months[] = {"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа",
                                   "сентября", "октября", "ноября", "декабря"};
    int64_t now = (int64_t)std::time(nullptr);
    if (sameDay(t, now)) return "Сегодня";
    if (sameDay(t, now - 86400)) return "Вчера";
    std::tm m = localTime(t), n = localTime(now);
    std::string r = std::to_string(m.tm_mday) + " " + months[m.tm_mon % 12];
    if (m.tm_year != n.tm_year) r += " " + std::to_string(1900 + m.tm_year);
    return r;
}
std::string listTime(int64_t t) {
    if (sameDay(t, (int64_t)std::time(nullptr))) return timeShort(t);
    std::tm m = localTime(t);
    char b[48];
    std::snprintf(b, sizeof b, "%02d.%02d", m.tm_mday, m.tm_mon + 1);
    return b;
}

std::string prefGet(const std::string &prefs, const std::string &key) {
    std::istringstream in(prefs);
    std::string line;
    while (std::getline(in, line))
        if (line.size() > key.size() && line.compare(0, key.size(), key) == 0 && line[key.size()] == '=')
            return line.substr(key.size() + 1);
    return "";
}

std::string Settings::encode() const {
    std::ostringstream o;
    o << "theme=" << theme << "\nfont=" << font << "\naccent=" << accent
      << "\ncustom=" << (int)(custom[0] * 255 + .5f) * 65536 + (int)(custom[1] * 255 + .5f) * 256 + (int)(custom[2] * 255 + .5f)
      << "\nfontSize=" << (int)fontSize << "\nradius=" << (int)radius << "\nwallpaper=" << wallpaper << "\nautolock=" << autolock
      << "\nanimations=" << animations << "\nenterSends=" << enterSends << "\ncompact=" << compact
      << "\nprivacy=" << privacy << "\nsecret=" << secret << "\n";
    return o.str();
}

Settings Settings::decode(const char *textIn) {
    Settings s;
    std::string p = textIn ? textIn : "";
    auto num = [&](const char *k, int def, int lo, int hi) {
        std::string v = prefGet(p, k);
        return v.empty() ? def : std::clamp(std::atoi(v.c_str()), lo, hi);
    };
    if (!prefGet(p, "theme").empty()) s.theme = prefGet(p, "theme");
    if (!prefGet(p, "font").empty()) s.font = prefGet(p, "font");
    s.accent = num("accent", 0, -1, 7);
    int c = num("custom", -1, -1, 0xFFFFFF);
    if (c >= 0) { s.custom[0] = (c >> 16) / 255.0f; s.custom[1] = ((c >> 8) & 255) / 255.0f; s.custom[2] = (c & 255) / 255.0f; }
    s.fontSize = (float)num("fontSize", 16, 13, 22);
    s.radius = (float)num("radius", 16, 2, 22);
    s.wallpaper = num("wallpaper", 3, 0, 4);
    s.autolock = num("autolock", 0, 0, 60);
    s.animations = num("animations", 1, 0, 1);
    s.enterSends = num("enterSends", 1, 0, 1);
    s.compact = num("compact", 0, 0, 1);
    s.privacy = num("privacy", 0, 0, 1);
    s.secret = num("secret", 0, 0, 1);
    return s;
}

// ---------- файлы ----------
static bool readDb(const std::string &path, tv_db **out) {
    size_t n = 0;
    void *data = SDL_LoadFile(path.c_str(), &n);
    if (!data) return false;
    *out = tv_deserialize((const uint8_t *)data, n);
    SDL_free(data);
    return true;
}

bool App::init(const std::string &data, const std::string &assets, std::string &error) {
    dataDir = data;
    assetDir = assets;
    SDL_CreateDirectory((dataDir + "fonts").c_str());
    std::string path = dataDir + "talvi.db", backup = path + ".bak";
    bool exists = SDL_GetPathInfo(path.c_str(), nullptr);
    bool hasBackup = SDL_GetPathInfo(backup.c_str(), nullptr);
    std::string notice;
    if (exists) {
        if (!readDb(path, &db)) { error = "Не удалось прочитать файл с данными:\n" + path; return false; }
        if (!db) {
            std::string broken = path + ".broken-" + std::to_string((long long)std::time(nullptr));
            if (!SDL_RenamePath(path.c_str(), broken.c_str())) { error = "Файл с данными повреждён:\n" + path; return false; }
            if (hasBackup) readDb(backup, &db);
            notice = db ? "Файл данных был повреждён — восстановил из копии" : "Файл данных повреждён. Он сохранён рядом, начинаем заново";
        }
    } else if (hasBackup) {
        readDb(backup, &db);
        if (db) notice = "Восстановил данные из резервной копии";
    }
    if (!db) db = tv_new();
    if (!db) { error = "Не хватает памяти"; return false; }
    savedRevision = seenRevision = db->revision;
    // копия заведомо исправного файла; после восстановления — сразу пересохраняем
    if (exists && notice.empty()) SDL_CopyFile(path.c_str(), backup.c_str());
    else if (!notice.empty() && db->user_count) savedRevision = db->revision - 1;

    loadFonts();
    std::string global = db->prefs;
    set = Settings::decode(global.c_str());
    int64_t last = std::atoll(prefGet(global, "user").c_str());
    const tv_user *u = tv_find_user(db, last);
    if (u) login(u->id, true);
    else if (db->user_count == 0) authTab = 1;
    if (!notice.empty()) toast(notice);
    return true;
}

bool App::save() {
    if (!db) return false;
    size_t n = 0;
    uint8_t *data = tv_serialize(db, &n);
    if (!data) return false;
    std::string path = dataDir + "talvi.db", tmp = path + ".tmp";
    bool ok = SDL_SaveFile(tmp.c_str(), data, n) && SDL_RenamePath(tmp.c_str(), path.c_str());
    free(data);
    if (ok) savedRevision = db->revision;
    if (!ok && !saveFailed) toast("Не получается сохранить данные на диск!");
    saveFailed = !ok;
    return ok;
}

void App::shutdown() {
    if (!db) return;
    stashDraft();
    // ответы помощника, которые ещё «печатаются»
    for (const auto &j : botJobs) tv_send(db, j.chat, TV_BOT_ID, j.text.c_str(), 0, (int64_t)std::time(nullptr));
    botJobs.clear();
    if (db->revision == savedRevision || save()) SDL_CopyFile((dataDir + "talvi.db").c_str(), (dataDir + "talvi.db.bak").c_str());
    tv_free(db);
    db = nullptr;
}

// ---------- шрифты ----------
bool App::addFont(const std::string &fontName, const std::string &regular, const std::string &bold, bool custom) {
    auto valid = [](const std::string &path) {
        SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "rb");
        if (!io) return false;
        unsigned char m[4] = {0};
        bool ok = SDL_ReadIO(io, m, 4) == 4 && SDL_GetIOSize(io) > 1024 &&
                  (!std::memcmp(m, "OTTO", 4) || !std::memcmp(m, "true", 4) || !std::memcmp(m, "ttcf", 4) || !std::memcmp(m, "\0\1\0\0", 4));
        SDL_CloseIO(io);
        return ok;
    };
    if (!valid(regular)) return false;
    ImGuiIO &io = ImGui::GetIO();
    auto load = [&](const std::string &path) -> ImFont * {
        ImFont *f = io.Fonts->AddFontFromFileTTF(path.c_str(), 16.0f);
        if (!f) return nullptr;
        // запасные шрифты: кириллица для своих шрифтов, символы и эмодзи
        for (auto &data : fallbackData) {
            ImFontConfig cfg;
            cfg.MergeMode = true;
            cfg.DstFont = f;
            cfg.FontDataOwnedByAtlas = false;
            io.Fonts->AddFontFromMemoryTTF(data.data(), (int)data.size(), 16.0f, &cfg);
        }
        return f;
    };
    FontFace face;
    face.name = fontName;
    face.custom = custom;
    face.regular = load(regular);
    if (!face.regular) return false;
    face.bold = (bold != regular && valid(bold)) ? load(bold) : nullptr;
    if (!face.bold) face.bold = face.regular;
    fonts.push_back(face);
    return true;
}

void App::loadFonts() {
    ImGuiIO &io = ImGui::GetIO();
    if (fallbackData.empty()) {
        std::vector<std::string> paths = {assetDir + "fonts/Inter-Regular.otf"};
#ifdef _WIN32
        const char *win = std::getenv("WINDIR");
        std::string root = std::string(win ? win : "C:\\Windows") + "\\Fonts\\";
        paths.push_back(root + "seguisym.ttf");
        paths.push_back(root + "seguiemj.ttf");
#else
        paths.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
#endif
        for (const auto &p : paths) {
            size_t n = 0;
            void *d = SDL_LoadFile(p.c_str(), &n);
            if (d && n > 1024) fallbackData.emplace_back((unsigned char *)d, (unsigned char *)d + n);
            SDL_free(d);
        }
    }
    auto have = [&](const std::string &n) {
        for (auto &f : fonts) if (f.name == n) return true;
        return false;
    };
    static const char *builtin[][4] = {{"Inter", "Inter-Regular.otf", "Inter-SemiBold.otf", ""},
                                       {"Fira Sans", "FiraSans-Regular.ttf", "FiraSans-SemiBold.ttf", ""},
                                       {"Bitter", "Bitter-Regular.ttf", "Bitter-SemiBold.ttf", ""},
                                       {"Comic Relief", "ComicRelief-Regular.ttf", "ComicRelief-Bold.ttf", ""},
                                       {"Anonymous Pro", "AnonymousPro-Regular.ttf", "AnonymousPro-Bold.ttf", ""}};
    for (auto &b : builtin)
        if (!have(b[0])) addFont(b[0], assetDir + "fonts/" + b[1], assetDir + "fonts/" + b[2], false);
    std::string dir = dataDir + "fonts";
    int count = 0;
    char **list = SDL_GlobDirectory(dir.c_str(), nullptr, 0, &count);
    for (int i = 0; list && i < count; i++) {
        std::string file = list[i];
        std::string low = utf8Lower(file);
        if (low.size() < 5 || (low.substr(low.size() - 4) != ".ttf" && low.substr(low.size() - 4) != ".otf")) continue;
        std::string n = file.substr(0, file.size() - 4);
        if (!have(n)) addFont(n, dir + "/" + file, dir + "/" + file, true);
    }
    SDL_free(list);
    if (fonts.empty()) {
        ImFont *f = io.Fonts->AddFontDefault();
        fonts.push_back({"Стандартный", f, f, false});
    }
}

// ---------- действия ----------
void App::toast(const std::string &s) {
    if (toasts.size() > 2) toasts.erase(toasts.begin());
    toasts.push_back({s, ImGui::GetTime()});
}

void App::applySettings() {
    G.motion = set.animations;
    G.base = set.fontSize;
}

void App::storeSettings() {
    applySettings();
    if (!me) {
        std::string global = set.encode();
        tv_set_prefs(db, 0, global.c_str());
        return;
    }
    tv_set_prefs(db, me, set.encode().c_str());
    // тема экрана входа повторяет последнюю выбранную
    std::string last = prefGet(db->prefs, "user");
    std::string global = set.encode() + (last.empty() ? "" : "user=" + last + "\n");
    tv_set_prefs(db, 0, global.c_str());
}

void App::login(int64_t user, bool rememberMe) {
    const tv_user *u = tv_find_user(db, user);
    if (!u) return;
    me = user;
    set = Settings::decode(u->prefs[0] ? u->prefs : db->prefs);
    if (!u->prefs[0]) set.secret = false;
    std::string global = set.encode() + (rememberMe ? "user=" + std::to_string((long long)user) + "\n" : "");
    tv_set_prefs(db, 0, global.c_str());
    tv_set_prefs(db, me, set.encode().c_str());
    applySettings();
    chat = 0;
    search[0] = query[0] = pass[0] = unlockPass[0] = 0;
    authError.clear();
    locked = false;
    overlay = Overlay::None;
    listScroll.reset();
    lastInput = ImGui::GetTime();
}

void App::logout() {
    stashDraft();
    std::string global = set.encode();
    tv_set_prefs(db, 0, global.c_str());
    me = chat = 0;
    locked = false;
    overlay = Overlay::None;
    authTab = 0;
    pass[0] = email[0] = name[0] = draft[0] = search[0] = oldPass[0] = newPass[0] = unlockPass[0] = 0;
    replyTo = editing = 0;
    toasts.clear();
}

void App::lock() {
    if (!me || locked) return;
    stashDraft();
    locked = true;
    overlay = Overlay::None;
    unlockPass[0] = 0;
    authError.clear();
    toasts.clear();
    ImGui::ClearActiveID();
}

void App::stashDraft() {
    if (me && chat && !editing) tv_set_draft(db, chat, me, draft);
}

void App::setComposer(const char *s) {
    std::snprintf(draft, sizeof draft, "%s", s);
    composerGen++;
    focusComposer = true;
    caretToEnd = true;
    ImGui::ClearActiveID();
}

void App::openChat(int64_t id, int64_t scrollToMsg) {
    const tv_chat *c = tv_find_chat(db, id);
    const tv_member *m = tv_find_member(c, me);
    if (!m) return;
    if (id != chat) {
        stashDraft();
        chat = id;
        replyTo = editing = 0;
        setComposer(m->draft);
        msgScroll.reset(true);
        freshFrom = db->next_id;
        born.clear();
        chatOpenedAt = ImGui::GetTime();
        chatSearchOpen = false;
        chatSearch[0] = 0;
        newBelow = 0;
        lastMsgCount = -1;
    }
    jumpTo = scrollToMsg;
    focusComposer = true;
    tv_mark_read(db, id, me);
}

void App::send() {
    if (!chat) return;
    std::string text = draft;
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return;
    if (editing) {
        tv_edit(db, editing, me, draft);
        cancelComposerMode();
        return;
    }
    if (!tv_send(db, chat, me, draft, replyTo, (int64_t)std::time(nullptr))) return;
    replyTo = 0;
    setComposer("");
    tv_set_draft(db, chat, me, "");
    msgScroll.stick = true;
    const tv_chat *c = tv_find_chat(db, chat);
    if (c && c->kind == TV_BOT) {
        std::string themeWanted;
        std::string answer = botReply(text, themeWanted);
        if (!themeWanted.empty()) { set.theme = themeWanted; set.accent = 0; storeSettings(); }
        double base = botJobs.empty() ? ImGui::GetTime() : std::max(ImGui::GetTime(), botJobs.back().due);
        botJobs.push_back({chat, me, answer, base + 1.1});
    }
}

void App::startReply(int64_t msg) {
    if (editing) cancelComposerMode();
    replyTo = msg;
    focusComposer = true;
}
void App::startEdit(int64_t msg) {
    const tv_msg *m = tv_find_msg(db, msg);
    if (!m || m->author != me) return;
    if (!editing) stashDraft();
    editing = msg;
    replyTo = 0;
    setComposer(m->text);
}
void App::cancelComposerMode() {
    if (editing) {
        editing = 0;
        const tv_member *m = tv_find_member(tv_find_chat(db, chat), me);
        setComposer(m ? m->draft : "");
    }
    replyTo = 0;
    focusComposer = true;
}

void App::open(Overlay o) {
    if (overlay == Overlay::None) overlayT = 0;
    else if (o != Overlay::None) overlayT = std::min(overlayT, .4f);
    overlay = o;
    overlayClosing = false;
    overlayFresh = true;
    ImGui::ClearActiveID();
    settingsScroll.reset();
    pickScroll.reset();
    if (o == Overlay::Settings) {
        const tv_user *u = tv_find_user(db, me);
        std::snprintf(profileName, sizeof profileName, "%s", u ? u->name : "");
        oldPass[0] = newPass[0] = 0;
    }
    if (o == Overlay::NewChat) { groupName[0] = 0; groupPick.clear(); newChatTab = 0; }
    if (o == Overlay::Palette) { query[0] = 0; paletteSel = 0; }
}
void App::closeOverlay() {
    overlayClosing = true;
    focusComposer = chat != 0;
}
void App::confirm(const std::string &title, const std::string &textIn, const std::string &label, std::function<void()> action) {
    confirmTitle = title;
    confirmText = textIn;
    confirmButton = label;
    confirmAction = std::move(action);
    open(Overlay::Confirm);
}

std::string App::userName(int64_t id) const {
    if (id == TV_BOT_ID) return "Помощник";
    const tv_user *u = tv_find_user(db, id);
    return u ? u->name : "Удалённый аккаунт";
}
std::string App::chatTitle(const tv_chat &c) const {
    if (c.kind != TV_DIRECT) return c.title;
    for (int i = 0; i < c.member_count; i++)
        if (c.members[i].user != me) return userName(c.members[i].user);
    return "Чат";
}
std::string App::chatSubtitle(const tv_chat &c) const {
    if (c.kind == TV_SAVED) return "заметки для себя";
    if (c.kind == TV_BOT) {
        for (const auto &j : botJobs) if (j.chat == c.id) return "печатает…";
        return "встроенный бот, работает без интернета";
    }
    if (c.kind == TV_GROUP) {
        int n = c.member_count;
        const char *w = (n % 10 == 1 && n % 100 != 11) ? " участник"
                        : (n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14)) ? " участника" : " участников";
        return std::to_string(n) + w;
    }
    for (int i = 0; i < c.member_count; i++)
        if (c.members[i].user != me) {
            const tv_user *u = tv_find_user(db, c.members[i].user);
            return u ? u->email : "";
        }
    return "";
}
int64_t App::chatSeed(const tv_chat &c) const {
    if (c.kind == TV_DIRECT)
        for (int i = 0; i < c.member_count; i++) if (c.members[i].user != me) return c.members[i].user;
    return c.id;
}
void App::chatAvatar(const tv_chat &c, ImVec2 center, float r, float a) {
    if (c.kind == TV_SAVED) avatarIcon(center, r, Icon::Bookmark, 4, a);
    else if (c.kind == TV_BOT) avatarIcon(center, r, Icon::Bot, 3, a);
    else avatar(center, r, chatTitle(c).c_str(), chatSeed(c), a);
}

std::vector<const tv_chat *> App::sortedChats() const {
    struct Row { const tv_chat *c; int pinned; int64_t last; };
    std::vector<Row> rows;
    for (int i = 0; i < db->chat_count; i++) {
        const tv_chat &c = db->chats[i];
        const tv_member *m = tv_find_member(&c, me);
        if (!m) continue;
        const tv_msg *last = tv_last_msg(db, c.id);
        // пустой личный чат виден только тому, кто его открыл первым
        if (c.kind == TV_DIRECT && !last && c.members[0].user != me && c.id != chat) continue;
        rows.push_back({&c, m->pinned, last ? last->id : c.id});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        return a.pinned != b.pinned ? a.pinned > b.pinned : a.last > b.last;
    });
    std::vector<const tv_chat *> out;
    for (auto &r : rows) out.push_back(r.c);
    return out;
}

void App::openFolder(const std::string &path) {
    std::string url = "file:///";
    for (unsigned char ch : path) {
        if (ch == '\\') url += '/';
        else if (std::isalnum(ch) || std::strchr("/:._-~", ch)) url += (char)ch;
        else { char b[8]; std::snprintf(b, sizeof b, "%%%02X", ch); url += b; }
    }
    size_t extra = url.find("file:////");
    if (extra == 0) url.erase(7, 1);
    if (!SDL_OpenURL(url.c_str())) toast("Папка: " + path);
}

void App::exportChat(int64_t id) {
    const tv_chat *c = tv_find_chat(db, id);
    if (!tv_find_member(c, me)) return;
    std::string out = "Переписка: " + chatTitle(*c) + "\r\n\r\n";
    for (int i = 0; i < db->msg_count; i++) {
        const tv_msg &m = db->msgs[i];
        if (m.chat != id) continue;
        std::tm t = localTime(m.time);
        char stamp[64];
        std::snprintf(stamp, sizeof stamp, "[%02d.%02d.%d %02d:%02d] ", t.tm_mday, t.tm_mon + 1, 1900 + t.tm_year, t.tm_hour, t.tm_min);
        out += stamp + userName(m.author) + ": " + m.text + "\r\n";
    }
    std::string dir = dataDir + "export";
    SDL_CreateDirectory(dir.c_str());
    std::string file = dir + "/chat-" + std::to_string((long long)id) + "-" + std::to_string((long long)std::time(nullptr)) + ".txt";
    if (SDL_SaveFile(file.c_str(), out.data(), out.size())) { toast("Переписка сохранена в папку export"); openFolder(dir); }
    else toast("Не удалось сохранить файл");
}

void App::celebrate() {
    std::mt19937 g{std::random_device{}()};
    std::uniform_real_distribution<float> u(0, 1);
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    for (int i = 0; i < 180; i++) {
        const ImVec4 &c = ACCENTS[1 + i % 7];
        confetti.push_back({ImVec2(u(g) * screen.x, -u(g) * screen.y * .5f), ImVec2((u(g) - .5f) * px(120), px(80 + u(g) * 220)),
                            2.5f + u(g) * 1.5f, px(4 + u(g) * 5), u(g) * 6.28f, ImGui::ColorConvertFloat4ToU32(c)});
    }
}

void App::unlockSecretTheme() {
    if (!set.secret) toast("Открыта секретная тема «Пергамент»!");
    set.secret = true;
    set.theme = "parchment";
    set.accent = 0;
    storeSettings();
    celebrate();
}

void App::submitAuth() {
    authError.clear();
    int64_t now = (int64_t)std::time(nullptr);
    if (authTab == 1) {
        uint8_t salt[16];
        randomBytes(salt, sizeof salt);
        int64_t id = tv_register(db, email, name, pass, salt, now);
        if (id > 0) { login(id, remember); name[0] = email[0] = 0; toast("Аккаунт создан. Добро пожаловать!"); save(); return; }
        authError = id == TV_BAD_EMAIL ? "Проверь адрес почты: нужен вид name@mail.ru"
                  : id == TV_EMAIL_TAKEN ? "Такая почта уже зарегистрирована"
                  : id == TV_BAD_NAME ? "Напиши, как тебя зовут"
                  : id == TV_BAD_PASSWORD ? "Пароль должен быть не короче 6 символов" : "Не получилось создать аккаунт";
    } else {
        int64_t id = tv_login(db, email, pass);
        if (id) { login(id, remember); email[0] = 0; return; }
        authError = "Неверная почта или пароль";
        pass[0] = 0;
        focusField = 3;
    }
    errorAt = ImGui::GetTime();
}

void App::tick() {
    double now = ImGui::GetTime();
    for (size_t i = 0; i < botJobs.size();) {
        if (now >= botJobs[i].due) {
            BotJob j = botJobs[i];
            botJobs.erase(botJobs.begin() + i);
            tv_send(db, j.chat, TV_BOT_ID, j.text.c_str(), 0, (int64_t)std::time(nullptr));
            if (j.chat == chat && j.user == me && !locked) tv_mark_read(db, chat, me);
        } else i++;
    }
    if (me && !locked && set.autolock > 0 && now - lastInput > set.autolock * 60.0) lock();
    if (db->revision != seenRevision) {
        if (seenRevision == savedRevision) dirtySince = now;
        seenRevision = db->revision;
        changedAt = now;
    }
    double wait = saveFailed ? 5.0 : 0.5;
    if (db->revision != savedRevision && (now - changedAt > wait || (!saveFailed && now - dirtySince > 4))) {
        if (!save()) changedAt = now;
    }
}

void App::shortcuts() {
    ImGuiIO &io = ImGui::GetIO();
    if (io.MouseDelta.x || io.MouseDelta.y || io.MouseDown[0] || io.MouseDown[1] || io.MouseWheel || io.InputQueueCharacters.Size)
        lastInput = ImGui::GetTime();
    for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++)
        if (ImGui::IsKeyDown((ImGuiKey)k)) { lastInput = ImGui::GetTime(); break; }

    static const ImGuiKey code[] = {ImGuiKey_UpArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow,
                                    ImGuiKey_RightArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_B, ImGuiKey_A};
    for (ImGuiKey k : {ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_B, ImGuiKey_A})
        if (ImGui::IsKeyPressed(k, false)) {
            konami = code[konami] == k ? konami + 1 : (k == ImGuiKey_UpArrow ? (konami == 2 ? 2 : 1) : 0);
            if (konami == 10) { konami = 0; celebrate(); toast("Тот самый код! Держи конфетти"); }
        }

    if (!me || locked) return;
    auto ctrl = [](ImGuiKey k) { return ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | k, ImGuiInputFlags_RouteGlobal); };
    if (ctrl(ImGuiKey_L)) lock();
    if (ctrl(ImGuiKey_K)) { if (overlay == Overlay::Palette) closeOverlay(); else open(Overlay::Palette); }
    if (ctrl(ImGuiKey_B)) {
        set.privacy = !set.privacy;
        storeSettings();
        toast(set.privacy ? "Режим от посторонних глаз включён" : "Режим от посторонних глаз выключен");
    }
    if (ctrl(ImGuiKey_F) && chat && overlay == Overlay::None) { chatSearchOpen = true; focusChatSearch = true; searchHit = 0; }
    if (ctrl(ImGuiKey_N) && overlay == Overlay::None) open(Overlay::NewChat);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        if (overlay != Overlay::None) closeOverlay();
        else if (chatSearchOpen) { chatSearchOpen = false; chatSearch[0] = 0; focusComposer = true; }
        else if (replyTo || editing) cancelComposerMode();
        else if (search[0]) { search[0] = 0; ImGui::ClearActiveID(); }
        else if (chat) { stashDraft(); chat = 0; }
    }
}

Palette App::targetPalette() const {
    const ThemeInfo &t = themeById(set.theme);
    Palette p = t.p;
    if (set.accent > 0 && set.accent < 8) p = withAccent(p, ACCENTS[set.accent]);
    else if (set.accent < 0) p = withAccent(p, ImVec4(set.custom[0], set.custom[1], set.custom[2], 1));
    return p;
}

// Плавный переход между темами и стиль стандартных элементов ImGui.
void App::applyStyle() {
    Palette target = targetPalette();
    if (!paletteReady || !set.animations) { shown = target; paletteReady = true; }
    else {
        ImVec4 *a = &shown.bg;
        const ImVec4 *b = &target.bg;
        float k = 1 - std::exp(-9 * G.dt), diff = 0;
        for (int i = 0; i < PALETTE_COLORS; i++) {
            a[i] = mix(a[i], b[i], k);
            diff = std::max({diff, std::fabs(a[i].x - b[i].x), std::fabs(a[i].y - b[i].y), std::fabs(a[i].z - b[i].z)});
        }
        if (diff < .004f) shown = target; else G.busy = true;
    }
    G.p = shown;
    ImGuiStyle &s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(px(8), px(8));
    s.WindowBorderSize = 0;
    s.PopupBorderSize = 1;
    s.PopupRounding = px(12);
    s.FrameRounding = px(8);
    s.GrabRounding = px(8);
    s.ItemSpacing = ImVec2(px(8), px(6));
    s.FramePadding = ImVec2(px(10), px(6));
    s.ScrollbarSize = px(8);
    ImVec4 *c = s.Colors;
    ImVec4 sel = G.p.accent; sel.w = .35f;
    c[ImGuiCol_Text] = G.p.text;
    c[ImGuiCol_TextDisabled] = G.p.muted;
    c[ImGuiCol_WindowBg] = G.p.bg;
    c[ImGuiCol_PopupBg] = G.p.panel;
    c[ImGuiCol_Border] = G.p.border;
    c[ImGuiCol_Header] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_HeaderActive] = G.p.hover;
    c[ImGuiCol_FrameBg] = c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = G.p.field;
    c[ImGuiCol_TextSelectedBg] = sel;
    c[ImGuiCol_InputTextCursor] = G.p.accent;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] =
        ImVec4(G.p.muted.x, G.p.muted.y, G.p.muted.z, .4f);
    c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = c[ImGuiCol_CheckMark] = G.p.accent;
    c[ImGuiCol_Button] = c[ImGuiCol_ButtonHovered] = c[ImGuiCol_ButtonActive] = G.p.field;
}

void App::beforeFrame() {
    if (wantFontReload) {
        wantFontReload = false;
        size_t before = fonts.size();
        loadFonts();
        toast(fonts.size() > before ? "Добавлено шрифтов: " + std::to_string(fonts.size() - before) : "Новых шрифтов не найдено");
    }
}

void App::frame() {
    ImGuiIO &io = ImGui::GetIO();
    G.dt = std::min(io.DeltaTime, 1.0f / 30);
    G.busy = G.ambient = false;
    G.alpha = 1;
    G.marks.clear();
    if (G.anim.size() > 20000) G.anim.clear();
    G.motion = set.animations;
    G.base = set.fontSize;
    G.face = &fonts.front();
    for (const auto &f : fonts) if (f.name == set.font) G.face = &f;

    shortcuts();
    tick();
    applyStyle();

    ImGui::PushFont(G.face->regular, fs());
    ImRect screen(ImVec2(0, 0), io.DisplaySize);
    ImGui::SetNextWindowPos(screen.Min);
    ImGui::SetNextWindowSize(screen.GetSize());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!me) drawAuth(screen);
    else if (locked) drawLock(screen);
    else drawMain(screen);
    if (me && !locked) contextMenus();
    ImGui::SetScrollX(0);
    ImGui::SetScrollY(0);
    ImGui::End();

    if (overlay != Overlay::None && me && !locked) drawOverlay(screen);
    drawToasts(screen);
    ImGui::PopFont();

    if (!botJobs.empty() || !toasts.empty() || !confetti.empty()) G.busy = true;
    if (db->revision != savedRevision) G.busy = true;
}

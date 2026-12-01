// Состояние приложения.
#pragma once
#include "core.h"
#include "gfx.hpp"
#include <SDL3/SDL.h>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// Название приложения задаётся здесь (и в CMakeLists.txt для имени exe).
constexpr const char *APP_NAME = "Talvi";
constexpr const char *APP_VERSION = "1.0";

struct Settings {
    std::string theme = "snow", font = "Inter";
    int accent = 0;                 // 0 — как в теме, 1..7 — готовые, -1 — свой
    float custom[3] = {0.35f, 0.55f, 0.85f};
    float fontSize = 16, radius = 16;
    int wallpaper = 3, autolock = 0; // autolock — минуты, 0 — выключено
    bool animations = true, enterSends = true, compact = false, privacy = false, secret = false;
    std::string encode() const;
    static Settings decode(const char *text);
};

std::string prefGet(const std::string &prefs, const std::string &key);
std::string botReply(const std::string &message, std::string &themeRequest);

enum class Overlay { None, Drawer, Settings, NewChat, Palette, Confirm, About };
struct Toast { std::string text; double born; };
struct BotJob { int64_t chat, user; std::string text; double due; };
struct Particle { ImVec2 pos, vel; float life, size, spin; ImU32 color; };

class App {
public:
    bool init(const std::string &dataDir, const std::string &assetDir, std::string &error);
    void shutdown();
    void beforeFrame();                 // вызвать до ImGui::NewFrame
    void frame();                       // один кадр интерфейса (между NewFrame и Render)
    bool wantsFrames() const { return G.busy; }
    bool save();

    tv_db *db = nullptr;
    std::string dataDir, assetDir;
    int64_t me = 0, chat = 0;
    bool locked = false, quitting = false;
    Settings set;
    Overlay overlay = Overlay::None;

private:
    // тема и шрифты
    std::vector<FontFace> fonts;
    std::vector<std::vector<unsigned char>> fallbackData;
    Palette shown{};
    bool paletteReady = false, wantFontReload = false;
    void loadFonts();
    bool addFont(const std::string &name, const std::string &regular, const std::string &bold, bool custom);
    void applyStyle();
    Palette targetPalette() const;

    // вход
    int authTab = 0;
    char email[TV_NAME_MAX] = "", name[TV_NAME_MAX] = "", pass[128] = "";
    bool showPass = false, remember = true;
    std::string authError;
    double errorAt = -10;
    int focusField = 0;

    // главный экран
    char draft[TV_TEXT_MAX + 1] = "", search[128] = "", chatSearch[128] = "";
    int composerGen = 0, searchHit = 0;
    bool caretToEnd = false;
    bool focusComposer = false, chatSearchOpen = false, focusChatSearch = false;
    int64_t replyTo = 0, editing = 0, menuMsg = 0, menuChat = 0;
    int64_t freshFrom = 0, flashMsg = 0, jumpTo = 0;
    double flashAt = -10, chatOpenedAt = -10;
    std::unordered_map<int64_t, double> born, popped;
    Scroll listScroll, msgScroll, settingsScroll, pickScroll;
    int lastMsgCount = 0, newBelow = 0;

    // окна
    float overlayT = 0;
    const char *pendingPopup = nullptr;
    std::string lastChatQuery;
    bool overlayClosing = false, overlayFresh = false;
    int settingsTab = 0, newChatTab = 0, paletteSel = 0, versionTaps = 0, konami = 0;
    char profileName[TV_NAME_MAX] = "", oldPass[128] = "", newPass[128] = "", groupName[TV_NAME_MAX] = "", query[128] = "";
    std::vector<int64_t> groupPick;
    std::string confirmTitle, confirmText, confirmButton;
    std::function<void()> confirmAction;
    char unlockPass[128] = "";

    std::vector<Toast> toasts;
    std::vector<BotJob> botJobs;
    std::vector<Particle> confetti;

    uint64_t savedRevision = 0, seenRevision = 0;
    double changedAt = 0, dirtySince = 0, lastInput = 0;
    bool saveFailed = false;

    // действия
    void toast(const std::string &s);
    void applySettings();
    void storeSettings();
    void login(int64_t user, bool rememberMe);
    void logout();
    void lock();
    void openChat(int64_t id, int64_t scrollToMsg = 0);
    void stashDraft();
    void setComposer(const char *s);
    void send();
    void startReply(int64_t msg);
    void startEdit(int64_t msg);
    void cancelComposerMode();
    void open(Overlay o);
    void closeOverlay();
    void confirm(const std::string &title, const std::string &text, const std::string &buttonLabel, std::function<void()> action);
    void exportChat(int64_t id);
    void openFolder(const std::string &path);
    void unlockSecretTheme();
    void celebrate();
    void submitAuth();
    std::string chatTitle(const tv_chat &c) const;
    std::string chatSubtitle(const tv_chat &c) const;
    std::string userName(int64_t id) const;
    int64_t chatSeed(const tv_chat &c) const;
    void chatAvatar(const tv_chat &c, ImVec2 center, float r, float a = 1.0f);
    std::vector<const tv_chat *> sortedChats() const;
    void shortcuts();
    void tick();

    // экраны
    void drawAuth(const ImRect &screen);
    void drawLock(const ImRect &screen);
    void drawMain(const ImRect &screen);
    void drawSidebar(const ImRect &r);
    void drawChat(const ImRect &r);
    void drawChatHeader(const ImRect &r, const tv_chat &c);
    void drawMessages(const ImRect &r, const tv_chat &c);
    float composerHeight(float width) const;
    void drawComposer(const ImRect &r);
    void drawBackground(const ImRect &r);
    void drawEmpty(const ImRect &r);
    void contextMenus();
    void drawOverlay(const ImRect &screen);
    void drawDrawer(const ImRect &screen, float t);
    void drawSettings(const ImRect &card);
    float settingsLook(float x, float y, float w);
    float settingsChats(float x, float y, float w);
    float settingsProfile(float x, float y, float w);
    float settingsPrivacy(float x, float y, float w);
    void drawNewChat(const ImRect &card);
    void drawPalette(const ImRect &card);
    void drawConfirm(const ImRect &card);
    void drawAbout(const ImRect &card);
    void drawToasts(const ImRect &screen);
};

std::string timeShort(int64_t t);
std::string dayLabel(int64_t t);
std::string listTime(int64_t t);
bool sameDay(int64_t a, int64_t b);
void randomBytes(uint8_t *out, size_t n);

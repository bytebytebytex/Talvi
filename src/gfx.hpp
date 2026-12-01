// Рисование и свои виджеты поверх Dear ImGui.
#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

struct Palette {
    ImVec4 bg, bg2, panel, field, hover, text, muted, accent, onAccent,
        bubbleIn, bubbleOut, textOut, mutedOut, border, danger, pattern;
};
constexpr int PALETTE_COLORS = sizeof(Palette) / sizeof(ImVec4);

struct ThemeInfo { const char *id; const char *name; bool secret; Palette p; };
const std::vector<ThemeInfo> &themes();
const ThemeInfo &themeById(const std::string &id);
extern const ImVec4 ACCENTS[8];
Palette withAccent(const Palette &base, ImVec4 accent);

struct FontFace { std::string name; ImFont *regular = nullptr; ImFont *bold = nullptr; bool custom = false; };

struct Gfx {
    float s = 1.0f;            // масштаб экрана
    float alpha = 1.0f;        // общая прозрачность (для появления окон)
    float dt = 1.0f / 60;
    float base = 16.0f;        // базовый размер шрифта
    bool motion = true;        // анимации включены
    bool busy = false;         // что-то движется — нужно рисовать дальше
    bool ambient = false;      // медленная фоновая анимация — хватит 30 кадров
    Palette p{};
    const FontFace *face = nullptr;
    std::unordered_map<ImGuiID, float> anim;
    std::map<std::string, ImRect> marks;   // координаты элементов (для автотеста)
};
extern Gfx G;

inline float px(float v) { return v * G.s; }
inline float fs(float rel = 1.0f) { return px(G.base * rel); }

ImVec4 rgb(uint32_t hex, float a = 1.0f);
ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t);
ImU32 col(const ImVec4 &c, float a = 1.0f);
float luminance(const ImVec4 &c);
float smooth(ImGuiID id, float target, float speed = 14.0f, float initial = -1e9f);
float smoothKey(const char *name, int64_t n, float target, float speed = 14.0f, float initial = -1e9f);
float easeOut(float t);

ImVec2 textSize(const char *s, float rel = 1.0f, bool bold = false, float wrap = 0.0f);
void text(ImVec2 pos, const ImVec4 &c, const char *s, float rel = 1.0f, bool bold = false, float wrap = 0.0f, float a = 1.0f);
void textCentered(ImVec2 center, const ImVec4 &c, const char *s, float rel = 1.0f, bool bold = false, float a = 1.0f);
// Одна строка не шире maxWidth, с многоточием.
void textClipped(ImVec2 pos, float maxWidth, const ImVec4 &c, const char *s, float rel = 1.0f, bool bold = false, float a = 1.0f);

enum class Icon { Menu, Search, Edit, Send, Pin, Close, Back, Heart, Settings, Lock, Eye, EyeOff, Reply, Trash,
                  Check, Checks, Plus, Down, More, Users, Logout, Copy, Folder, Palette, Info, Bookmark, Bot };
void icon(Icon i, ImVec2 c, float size, ImU32 color, float thickness = 0.0f);

void mark(const std::string &name, const ImRect &r);
bool hit(const char *id, const ImRect &r, bool *hovered = nullptr, bool *held = nullptr);
void tooltip(const char *s);

enum class Btn { Primary, Soft, Ghost, Danger };
bool button(const char *id, const ImRect &r, const char *label, Btn style = Btn::Primary);
bool iconButton(const char *id, ImVec2 center, float radius, Icon i, const char *tip = nullptr, bool active = false);
// Поле ввода. Возвращает true, когда нажат Enter.
bool field(const char *id, const ImRect &r, const char *hint, char *buf, size_t size,
           ImGuiInputTextFlags flags = 0, bool focus = false, Icon const *lead = nullptr, float trailing = 0.0f);
bool toggle(const char *id, ImVec2 pos, bool value);
bool slider(const char *id, const ImRect &r, float *v, float mn, float mx);
bool chip(const char *id, ImVec2 &cursor, const char *label, bool selected);

void avatar(ImVec2 c, float r, const char *name, int64_t seed, float a = 1.0f);
void avatarIcon(ImVec2 c, float r, Icon i, int64_t seed, float a = 1.0f);
void logo(ImVec2 c, float size, float a = 1.0f);
void shadow(const ImRect &r, float rounding, float strength = 1.0f);

// Своя плавная прокрутка.
struct Scroll {
    float pos = 0, target = 0, content = 0, grab = 0;
    bool stick = false, dragging = false;
    float update(const ImRect &view);            // вызвать до рисования содержимого
    void bar(const char *id, const ImRect &view); // после рисования
    void reset(bool toBottom = false);
    float maxFor(const ImRect &view) const { return content > view.GetHeight() ? content - view.GetHeight() : 0; }
};

std::string utf8Lower(const std::string &s);          // русские и латинские буквы, ё = е
std::string firstLetters(const char *name);
std::string oneLine(const std::string &s);

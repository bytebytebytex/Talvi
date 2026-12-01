#include "gfx.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

Gfx G;

ImVec4 rgb(uint32_t h, float a) {
    return ImVec4(((h >> 16) & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, (h & 255) / 255.0f, a);
}
ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}
ImU32 col(const ImVec4 &c, float a) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * a * G.alpha));
}
float luminance(const ImVec4 &c) { return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z; }

float smooth(ImGuiID id, float target, float speed, float initial) {
    auto it = G.anim.find(id);
    if (it == G.anim.end()) it = G.anim.emplace(id, initial > -1e8f ? initial : target).first;
    float &v = it->second;
    if (!G.motion) return v = target;
    v += (target - v) * (1.0f - std::exp(-speed * G.dt));
    float eps = std::max(0.002f, std::fabs(target) * 0.0005f);
    if (std::fabs(target - v) < eps) v = target; else G.busy = true;
    return v;
}
float smoothKey(const char *name, int64_t n, float target, float speed, float initial) {
    ImGuiID id = ImHashData(&n, sizeof n, ImHashStr(name));
    return smooth(id, target, speed, initial);
}
float easeOut(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float u = 1 - t;
    return 1 - u * u * u;
}

static ImFont *fontFor(bool bold) {
    if (!G.face) return ImGui::GetFont();
    return bold ? G.face->bold : G.face->regular;
}
ImVec2 textSize(const char *s, float rel, bool bold, float wrap) {
    return fontFor(bold)->CalcTextSizeA(fs(rel), FLT_MAX, wrap, s);
}
void text(ImVec2 pos, const ImVec4 &c, const char *s, float rel, bool bold, float wrap, float a) {
    ImGui::GetWindowDrawList()->AddText(fontFor(bold), fs(rel), ImVec2(std::floor(pos.x), std::floor(pos.y)),
                                        col(c, a), s, nullptr, wrap);
}
void textCentered(ImVec2 center, const ImVec4 &c, const char *s, float rel, bool bold, float a) {
    ImVec2 z = textSize(s, rel, bold);
    text(ImVec2(center.x - z.x / 2, center.y - z.y / 2), c, s, rel, bold, 0, a);
}

std::string oneLine(const std::string &s) {
    std::string r = s;
    for (char &c : r) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return r;
}

void textClipped(ImVec2 pos, float maxWidth, const ImVec4 &c, const char *s, float rel, bool bold, float a) {
    if (maxWidth <= 0) return;
    std::string line = oneLine(std::string(s).substr(0, 600));
    if (textSize(line.c_str(), rel, bold).x > maxWidth) {
        float dots = textSize("…", rel, bold).x;
        const char *rest = nullptr;
        fontFor(bold)->CalcTextSizeA(fs(rel), std::max(1.0f, maxWidth - dots), 0, line.c_str(), nullptr, &rest);
        line.resize(rest ? (size_t)(rest - line.c_str()) : 0);
        line += "…";
    }
    text(pos, c, line.c_str(), rel, bold, 0, a);
}

void icon(Icon i, ImVec2 c, float size, ImU32 color, float t) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    float h = size / 2;
    if (t <= 0) t = std::max(1.2f, size * 0.095f);
    auto P = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };
    auto line = [&](float x1, float y1, float x2, float y2) {
        d->AddLine(P(x1, y1), P(x2, y2), color, t);
        d->AddCircleFilled(P(x1, y1), t * 0.5f, color, 8);
        d->AddCircleFilled(P(x2, y2), t * 0.5f, color, 8);
    };
    switch (i) {
    case Icon::Menu: line(-.75f, -.55f, .75f, -.55f); line(-.75f, 0, .75f, 0); line(-.75f, .55f, .75f, .55f); break;
    case Icon::Search: d->AddCircle(P(-.15f, -.15f), h * .55f, color, 24, t); line(.28f, .28f, .75f, .75f); break;
    case Icon::Edit:
        line(-.65f, .65f, -.55f, .25f); line(-.55f, .25f, .4f, -.7f); line(.4f, -.7f, .7f, -.4f);
        line(.7f, -.4f, -.25f, .55f); line(-.25f, .55f, -.65f, .65f); break;
    case Icon::Send:
        d->AddTriangleFilled(P(-.8f, -.72f), P(.9f, 0), P(-.35f, 0), color);
        d->AddTriangleFilled(P(-.8f, .72f), P(.9f, 0), P(-.35f, .07f), color); break;
    case Icon::Pin:
        line(-.35f, -.75f, .35f, -.75f); line(-.22f, -.75f, -.3f, -.05f); line(.22f, -.75f, .3f, -.05f);
        line(-.55f, .12f, .55f, .12f); line(-.3f, -.05f, -.55f, .12f); line(.3f, -.05f, .55f, .12f);
        line(0, .12f, 0, .8f); break;
    case Icon::Close: line(-.55f, -.55f, .55f, .55f); line(-.55f, .55f, .55f, -.55f); break;
    case Icon::Back: line(.2f, -.6f, -.4f, 0); line(-.4f, 0, .2f, .6f); break;
    case Icon::Down: line(-.55f, -.2f, 0, .35f); line(0, .35f, .55f, -.2f); break;
    case Icon::Heart:
        d->PathLineTo(P(0, .75f));
        d->PathBezierCubicCurveTo(P(-.4f, .45f), P(-.9f, .1f), P(-.9f, -.3f), 10);
        d->PathBezierCubicCurveTo(P(-.9f, -.85f), P(-.2f, -.9f), P(0, -.4f), 10);
        d->PathBezierCubicCurveTo(P(.2f, -.9f), P(.9f, -.85f), P(.9f, -.3f), 10);
        d->PathBezierCubicCurveTo(P(.9f, .1f), P(.4f, .45f), P(0, .75f), 10);
        d->PathFillConcave(color); break;
    case Icon::Settings:
        for (int k = 0; k < 3; k++) {
            float y = -.6f + k * .6f, knob = k == 1 ? -.3f : .3f;
            line(-.75f, y, knob - .28f, y); line(knob + .28f, y, .75f, y);
            d->AddCircle(P(knob, y), h * .2f, color, 16, t);
        } break;
    case Icon::Lock:
        d->AddRect(P(-.55f, -.05f), P(.55f, .75f), color, h * .18f, t);
        d->PathArcTo(P(0, -.35f), h * .35f, IM_PI, IM_PI * 2, 16); d->PathStroke(color, t);
        line(-.35f, -.35f, -.35f, -.05f); line(.35f, -.35f, .35f, -.05f); break;
    case Icon::Eye: case Icon::EyeOff:
        d->AddBezierCubic(P(-.85f, 0), P(-.4f, -.75f), P(.4f, -.75f), P(.85f, 0), color, t);
        d->AddBezierCubic(P(-.85f, 0), P(-.4f, .75f), P(.4f, .75f), P(.85f, 0), color, t);
        d->AddCircleFilled(c, h * .22f, color, 16);
        if (i == Icon::EyeOff) line(-.7f, .7f, .7f, -.7f);
        break;
    case Icon::Reply:
        line(-.2f, -.55f, -.7f, -.1f); line(-.7f, -.1f, -.2f, .35f); line(-.7f, -.1f, .2f, -.1f);
        d->AddBezierCubic(P(.2f, -.1f), P(.6f, -.1f), P(.75f, .2f), P(.75f, .6f), color, t); break;
    case Icon::Trash:
        line(-.65f, -.45f, .65f, -.45f); line(-.25f, -.7f, .25f, -.7f); line(-.48f, -.45f, -.38f, .72f);
        line(.48f, -.45f, .38f, .72f); line(-.38f, .72f, .38f, .72f); break;
    case Icon::Check: line(-.6f, .05f, -.2f, .45f); line(-.2f, .45f, .6f, -.4f); break;
    case Icon::Checks:
        line(-.9f, .05f, -.55f, .4f); line(-.55f, .4f, .2f, -.4f); line(-.05f, .3f, .05f, .4f); line(.05f, .4f, .85f, -.4f); break;
    case Icon::Plus: line(-.65f, 0, .65f, 0); line(0, -.65f, 0, .65f); break;
    case Icon::More: for (int k = -1; k <= 1; k++) d->AddCircleFilled(P(0, k * .55f), t * .85f, color, 12); break;
    case Icon::Users:
        d->AddCircle(P(-.25f, -.35f), h * .3f, color, 20, t);
        d->PathArcTo(P(-.25f, .75f), h * .55f, IM_PI, IM_PI * 2, 20); d->PathStroke(color, t);
        d->AddCircle(P(.48f, -.2f), h * .22f, color, 16, t);
        d->PathArcTo(P(.48f, .65f), h * .38f, IM_PI * 1.5f, IM_PI * 2, 12); d->PathStroke(color, t); break;
    case Icon::Logout:
        line(.05f, -.7f, -.6f, -.7f); line(-.6f, -.7f, -.6f, .7f); line(-.6f, .7f, .05f, .7f);
        line(-.15f, 0, .75f, 0); line(.4f, -.35f, .75f, 0); line(.4f, .35f, .75f, 0); break;
    case Icon::Copy:
        d->AddRect(P(-.3f, -.3f), P(.7f, .75f), color, h * .15f, t);
        line(-.65f, .35f, -.65f, -.7f); line(-.65f, -.7f, .3f, -.7f); break;
    case Icon::Folder:
        line(-.75f, -.5f, -.25f, -.5f); line(-.25f, -.5f, 0, -.28f); line(0, -.28f, .75f, -.28f);
        line(.75f, -.28f, .75f, .6f); line(.75f, .6f, -.75f, .6f); line(-.75f, .6f, -.75f, -.5f); break;
    case Icon::Palette:
        d->AddCircle(c, h * .78f, color, 28, t);
        d->AddCircleFilled(P(-.35f, -.15f), h * .13f, color); d->AddCircleFilled(P(0, -.42f), h * .13f, color);
        d->AddCircleFilled(P(.37f, -.18f), h * .13f, color); d->AddCircleFilled(P(.15f, .35f), h * .2f, color); break;
    case Icon::Info: d->AddCircle(c, h * .78f, color, 28, t); line(0, -.05f, 0, .4f); d->AddCircleFilled(P(0, -.38f), t * .8f, color); break;
    case Icon::Bookmark:
        line(-.45f, -.7f, .45f, -.7f); line(.45f, -.7f, .45f, .7f); line(.45f, .7f, 0, .3f);
        line(0, .3f, -.45f, .7f); line(-.45f, .7f, -.45f, -.7f); break;
    case Icon::Bot:
        d->AddRect(P(-.7f, -.35f), P(.7f, .65f), color, h * .3f, t);
        line(0, -.35f, 0, -.65f); d->AddCircleFilled(P(0, -.72f), t * .9f, color);
        d->AddCircleFilled(P(-.28f, .15f), t * .9f, color); d->AddCircleFilled(P(.28f, .15f), t * .9f, color); break;
    }
}

void mark(const std::string &name, const ImRect &r) { G.marks[name] = r; }

bool hit(const char *id, const ImRect &r, bool *hovered, bool *held) {
    mark(id, r);
    ImGui::SetCursorScreenPos(r.Min);
    bool clicked = ImGui::InvisibleButton(id, ImVec2(std::max(1.0f, r.GetWidth()), std::max(1.0f, r.GetHeight())));
    bool h = ImGui::IsItemHovered();
    if (h) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (hovered) *hovered = h;
    if (held) *held = ImGui::IsItemActive();
    return clicked;
}

void tooltip(const char *s) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(10), px(6)));
    ImGui::SetTooltip("%s", s);
    ImGui::PopStyleVar();
}

bool button(const char *id, const ImRect &r, const char *label, Btn style) {
    bool hov, held;
    bool clicked = hit(id, r, &hov, &held);
    ImGuiID key = ImGui::GetItemID();
    float h = smooth(key, hov ? 1.0f : 0.0f);
    float press = smooth(key + 1, held ? 1.0f : 0.0f, 28);
    ImRect q = r;
    q.Expand(-press * px(1.5f));
    ImVec4 fill, ink;
    switch (style) {
    case Btn::Primary: fill = mix(G.p.accent, luminance(G.p.accent) > .6f ? ImVec4(0, 0, 0, 1) : ImVec4(1, 1, 1, 1), h * .12f); ink = G.p.onAccent; break;
    case Btn::Danger:  fill = mix(G.p.danger, ImVec4(0, 0, 0, 1), h * .12f); ink = ImVec4(1, 1, 1, 1); break;
    case Btn::Soft:    fill = G.p.accent; fill.w = .13f + h * .09f; ink = G.p.accent; break;
    default:           fill = G.p.hover; fill.w *= h; ink = G.p.text; break;
    }
    ImGui::GetWindowDrawList()->AddRectFilled(q.Min, q.Max, col(fill), px(11));
    textCentered(q.GetCenter(), ink, label, .95f, true);
    return clicked;
}

bool iconButton(const char *id, ImVec2 c, float radius, Icon i, const char *tip, bool active) {
    bool hov;
    bool clicked = hit(id, ImRect(c.x - radius, c.y - radius, c.x + radius, c.y + radius), &hov);
    ImGuiID key = ImGui::GetItemID();
    float h = smooth(key, hov ? 1.0f : 0.0f);
    float on = smooth(key + 1, active ? 1.0f : 0.0f);
    ImVec4 bg = mix(G.p.hover, ImVec4(G.p.accent.x, G.p.accent.y, G.p.accent.z, .16f), on);
    bg.w *= std::max(h, on);
    ImGui::GetWindowDrawList()->AddCircleFilled(c, radius * (.85f + .15f * std::max(h, on)), col(bg), 32);
    icon(i, c, radius * 1.05f, col(mix(mix(G.p.muted, G.p.text, h), G.p.accent, on)));
    if (tip) tooltip(tip);
    return clicked;
}

bool field(const char *id, const ImRect &r, const char *hint, char *buf, size_t size, ImGuiInputTextFlags flags,
           bool focus, Icon const *lead, float trailing) {
    mark(id, r);
    ImDrawList *d = ImGui::GetWindowDrawList();
    std::string label = std::string("##") + id;
    ImGuiID key = ImGui::GetID(label.c_str());
    bool active = ImGui::GetActiveID() == key;
    float a = smooth(key + 2, active ? 1.0f : 0.0f);
    float round = std::min(px(12), r.GetHeight() / 2);
    d->AddRectFilled(r.Min, r.Max, col(G.p.field), round);
    d->AddRect(r.Min, r.Max, col(mix(G.p.border, G.p.accent, a)), round, px(1.0f + a * .6f));
    float left = px(14);
    if (lead) {
        icon(*lead, ImVec2(r.Min.x + px(20), r.GetCenter().y), px(17), col(mix(G.p.muted, G.p.accent, a)));
        left = px(36);
    }
    float line = ImGui::GetFontSize();
    ImGui::SetCursorScreenPos(ImVec2(r.Min.x + left, r.GetCenter().y - line / 2));
    ImGui::SetNextItemWidth(r.GetWidth() - left - px(10) - trailing);
    if (focus) ImGui::SetKeyboardFocusHere();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, G.alpha);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImGui::ColorConvertFloat4ToU32(G.p.muted));
    bool enter = ImGui::InputTextWithHint(label.c_str(), hint, buf, size, flags | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
    return enter;
}

bool toggle(const char *id, ImVec2 pos, bool value) {
    ImRect r(pos, ImVec2(pos.x + px(44), pos.y + px(26)));
    bool clicked = hit(id, r);
    float v = smooth(ImGui::GetItemID(), value ? 1.0f : 0.0f, 18);
    ImDrawList *d = ImGui::GetWindowDrawList();
    ImVec4 off = G.p.muted; off.w = .35f;
    d->AddRectFilled(r.Min, r.Max, col(mix(off, G.p.accent, v)), px(13));
    d->AddCircleFilled(ImVec2(r.Min.x + px(13) + v * px(18), r.GetCenter().y), px(10), col(mix(ImVec4(1, 1, 1, 1), G.p.onAccent, v)), 24);
    return clicked;
}

bool slider(const char *id, const ImRect &r, float *v, float mn, float mx) {
    bool hov, held;
    hit(id, r, &hov, &held);
    ImGuiID key = ImGui::GetItemID();
    bool changed = false;
    if (held) {
        float t = std::clamp((ImGui::GetIO().MousePos.x - r.Min.x - px(9)) / (r.GetWidth() - px(18)), 0.0f, 1.0f);
        float nv = std::round(mn + t * (mx - mn));
        if (nv != *v) { *v = nv; changed = true; }
    }
    float t = (*v - mn) / (mx - mn);
    float grow = smooth(key, hov || held ? 1.0f : 0.0f);
    float y = r.GetCenter().y, x = r.Min.x + px(9) + t * (r.GetWidth() - px(18));
    ImDrawList *d = ImGui::GetWindowDrawList();
    ImVec4 off = G.p.muted; off.w = .3f;
    d->AddRectFilled(ImVec2(r.Min.x, y - px(2.5f)), ImVec2(r.Max.x, y + px(2.5f)), col(off), px(3));
    d->AddRectFilled(ImVec2(r.Min.x, y - px(2.5f)), ImVec2(x, y + px(2.5f)), col(G.p.accent), px(3));
    d->AddCircleFilled(ImVec2(x, y), px(8 + grow * 2), col(G.p.accent), 24);
    return changed;
}

bool chip(const char *id, ImVec2 &cursor, const char *label, bool selected) {
    float w = textSize(label, .9f).x + px(26), h = px(32);
    ImRect r(cursor, ImVec2(cursor.x + w, cursor.y + h));
    bool hov;
    bool clicked = hit(id, r, &hov);
    ImGuiID key = ImGui::GetItemID();
    float on = smooth(key, selected ? 1.0f : 0.0f);
    float hv = smooth(key + 1, hov ? 1.0f : 0.0f);
    ImVec4 idle = mix(G.p.field, G.p.hover, hv * .7f);
    ImGui::GetWindowDrawList()->AddRectFilled(r.Min, r.Max, col(mix(idle, G.p.accent, on)), h / 2);
    textCentered(r.GetCenter(), mix(G.p.text, G.p.onAccent, on), label, .9f);
    cursor.x = r.Max.x + px(8);
    return clicked;
}

std::string firstLetters(const char *name) {
    std::string out;
    const char *p = name;
    int words = 0;
    while (*p && words < 2) {
        while (*p == ' ') p++;
        if (!*p) break;
        unsigned c = 0;
        int n = ImTextCharFromUtf8(&c, p, nullptr);
        if (c >= 'a' && c <= 'z') c -= 32;
        else if (c >= 0x430 && c <= 0x44F) c -= 32;
        else if (c == 0x451) c = 0x401;
        char b[5];
        ImTextCharToUtf8(b, c);
        out += b;
        words++;
        p += n;
        while (*p && *p != ' ') p++;
    }
    return out;
}

std::string utf8Lower(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    const char *p = s.c_str(), *end = p + s.size();
    while (p < end) {
        unsigned c = 0;
        int n = ImTextCharFromUtf8(&c, p, end);
        if (n <= 0) break;
        p += n;
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (c >= 0x410 && c <= 0x42F) c += 32;
        else if (c == 0x401 || c == 0x451) c = 0x435;
        char b[5];
        ImTextCharToUtf8(b, c);
        out += b;
    }
    return out;
}

static void avatarBase(ImVec2 c, float r, int64_t seed, float a) {
    static const uint32_t tones[][2] = {{0xF28B82, 0xD9534F}, {0xFFB86B, 0xE8833A}, {0x8FD19E, 0x4CA86A},
                                        {0x7FCBD8, 0x3A9BB0}, {0x8AB4F8, 0x4A7FD6}, {0xB7A1F2, 0x8066D6},
                                        {0xF2A1C9, 0xD6609C}, {0xC9B18F, 0x9C7E57}};
    const uint32_t *t = tones[((uint64_t)seed * 3 + (uint64_t)seed / 8) % 8];
    ImDrawList *d = ImGui::GetWindowDrawList();
    int from = d->VtxBuffer.Size;
    d->AddCircleFilled(c, r, col(ImVec4(1, 1, 1, 1), a), 40);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(d, from, d->VtxBuffer.Size, ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r),
        ImGui::ColorConvertFloat4ToU32(rgb(t[0])), ImGui::ColorConvertFloat4ToU32(rgb(t[1])));
}
void avatar(ImVec2 c, float r, const char *name, int64_t seed, float a) {
    avatarBase(c, r, seed, a);
    textCentered(c, ImVec4(1, 1, 1, 1), firstLetters(name).c_str(), r / px(G.base) * .82f, true, a);
}
void avatarIcon(ImVec2 c, float r, Icon i, int64_t seed, float a) {
    avatarBase(c, r, seed, a);
    icon(i, c, r * 1.1f, col(ImVec4(1, 1, 1, 1), a));
}

// Значок приложения: облачко сообщения со снежинкой, которая медленно вращается.
void logo(ImVec2 c, float size, float a) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    float h = size / 2;
    d->AddRectFilled(ImVec2(c.x - h, c.y - h), ImVec2(c.x + h, c.y + h), col(G.p.accent, a), size * .28f);
    ImVec2 m(c.x, c.y - h * .04f);
    float r = h * .62f;
    d->AddTriangleFilled(ImVec2(m.x - r * .86f, m.y + r * .35f), ImVec2(m.x - r * .25f, m.y + r * .9f),
                         ImVec2(m.x - r * .95f, m.y + r * 1.12f), col(G.p.onAccent, a));
    d->AddCircleFilled(m, r, col(G.p.onAccent, a), 48);
    float turn = 0;
    if (G.motion) { G.ambient = true; turn = (float)std::fmod(ImGui::GetTime() * .25, IM_PI / 3.0); }
    float arm = r * .68f, t = std::max(1.2f, size * .045f);
    ImU32 ink = col(G.p.accent, a);
    for (int i = 0; i < 6; i++) {
        float angle = turn + i * IM_PI / 3 - IM_PI / 2;
        auto at = [&](float len, float off) { return ImVec2(m.x + std::cos(angle + off) * len, m.y + std::sin(angle + off) * len); };
        d->AddLine(m, at(arm, 0), ink, t);
        d->AddLine(at(arm * .55f, 0), at(arm * .86f, .27f), ink, t);
        d->AddLine(at(arm * .55f, 0), at(arm * .86f, -.27f), ink, t);
    }
}

void shadow(const ImRect &r, float rounding, float strength) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    for (int i = 1; i <= 8; i++) {
        float g = px((float)i * 2.0f);
        d->AddRectFilled(ImVec2(r.Min.x - g, r.Min.y - g + px(5)), ImVec2(r.Max.x + g, r.Max.y + g + px(5)),
                         col(ImVec4(0, 0, 0, 1), .012f * strength), rounding + g);
    }
}

void Scroll::reset(bool toBottom) {
    pos = target = 0;
    content = 0;
    stick = toBottom;
    dragging = false;
}

float Scroll::update(const ImRect &view) {
    float mx = maxFor(view);
    ImGuiIO &io = ImGui::GetIO();
    bool over = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                view.Contains(io.MousePos);
    if (over && io.MouseWheel != 0 && mx > 0) {
        target = std::clamp(target - io.MouseWheel * px(90), 0.0f, mx);
        if (stick || io.MouseWheel > 0) stick = target >= mx - 1;
        else if (target >= mx - 1) stick = true;
    }
    if (stick) target = mx;
    target = std::clamp(target, 0.0f, mx);
    if (!G.motion || dragging) pos = target;
    else {
        pos += (target - pos) * (1 - std::exp(-18 * G.dt));
        if (std::fabs(target - pos) < .5f) pos = target; else G.busy = true;
    }
    pos = std::clamp(pos, 0.0f, mx);
    return pos;
}

void Scroll::bar(const char *id, const ImRect &view) {
    float mx = maxFor(view);
    if (mx <= 0) { dragging = false; return; }
    float vh = view.GetHeight(), len = std::max(px(32), vh * vh / content), travel = vh - len - px(4);
    float y = view.Min.y + px(2) + travel * (pos / mx);
    ImRect track(view.Max.x - px(11), view.Min.y, view.Max.x, view.Max.y);
    ImGui::SetCursorScreenPos(track.Min);
    ImGui::InvisibleButton(id, track.GetSize());
    bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    float my = ImGui::GetIO().MousePos.y;
    if (ImGui::IsItemActivated()) grab = (my >= y && my <= y + len) ? my - y : len / 2;
    dragging = held;
    if (held && travel > 0) {
        target = pos = std::clamp((my - grab - view.Min.y - px(2)) / travel, 0.0f, 1.0f) * mx;
        stick = pos >= mx - 1;
    }
    float w = smooth(ImGui::GetItemID(), hov || held ? 1.0f : 0.0f);
    ImVec4 c = G.p.muted;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(view.Max.x - px(6 + w * 3), y), ImVec2(view.Max.x - px(2), y + len),
                                              col(c, .35f + w * .3f), px(4));
}

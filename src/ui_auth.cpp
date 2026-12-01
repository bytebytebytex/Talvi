// Экран входа и регистрации, экран блокировки.
#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

static void floatingBackground(const ImRect &screen) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilledMultiColor(screen.Min, screen.Max, col(G.p.bg), col(G.p.bg), col(mix(G.p.bg2, G.p.accent, .12f)), col(G.p.bg2));
    double t = G.motion ? ImGui::GetTime() : 0;
    for (int i = 0; i < 7; i++) {
        float fx = std::fmod(.13f + i * .31f, 1.0f), fy = std::fmod(.21f + i * .47f, 1.0f);
        ImVec2 c(screen.Min.x + screen.GetWidth() * fx + (float)std::sin(t * (.17 + i * .021) + i) * px(46),
                 screen.Min.y + screen.GetHeight() * fy + (float)std::cos(t * (.13 + i * .017) + i * 2) * px(38));
        float r = px(44 + (i * 37) % 90);
        d->AddCircleFilled(c, r, col(G.p.accent, .055f), 64);
        d->AddCircle(c, r * 1.35f, col(G.p.accent, .05f), 64, px(1.5f));
    }
    if (G.motion) G.ambient = true;
}

void App::drawAuth(const ImRect &screen) {
    floatingBackground(screen);

    if (iconButton("auth.theme", ImVec2(screen.Max.x - px(36), px(36)), px(20), Icon::Palette, "Сменить тему")) {
        const auto &list = themes();
        size_t i = 0;
        for (size_t k = 0; k < list.size(); k++) if (set.theme == list[k].id) i = k;
        do i = (i + 1) % list.size(); while (list[i].secret);
        set.theme = list[i].id;
        set.accent = 0;
        storeSettings();
        toast(std::string("Тема: ") + list[i].name);
    }

    float reg = smoothKey("auth.reg", 0, authTab == 1 ? 1.0f : 0.0f, 14);
    float intro = easeOut(smoothKey("auth.intro", 0, 1.0f, 6, 0.0f));
    bool accounts = db->user_count > 0;
    float loginExtra = accounts ? px(62) : 0;
    float extra = loginExtra + (px(56) - loginExtra) * reg;
    float w = std::min(px(410), screen.GetWidth() - px(32));
    float h = px(458) + extra;
    ImVec2 pos(std::floor(screen.GetCenter().x - w / 2), std::floor(std::max(px(10), screen.GetCenter().y - h / 2) + (1 - intro) * px(30)));
    ImRect card(pos, ImVec2(pos.x + w, pos.y + h));
    G.alpha = intro;
    shadow(card, px(22), 1.2f);
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(card.Min, card.Max, col(G.p.panel), px(22));

    float cx = card.GetCenter().x, x = card.Min.x + px(30), iw = w - px(60), y = card.Min.y + px(24);
    logo(ImVec2(cx, y + px(32)), px(64));
    y += px(78);
    textCentered(ImVec2(cx, y + px(12)), G.p.text, APP_NAME, 1.7f, true);
    y += px(30);
    textCentered(ImVec2(cx, y + px(10)), G.p.muted, "Уютный мессенджер на твоём компьютере", .85f);
    y += px(32);

    // переключатель «Вход / Регистрация»
    ImRect tabs(x, y, x + iw, y + px(40));
    d->AddRectFilled(tabs.Min, tabs.Max, col(G.p.field), px(12));
    float half = (iw - px(8)) / 2;
    ImVec2 pill(x + px(4) + half * reg, y + px(4));
    d->AddRectFilled(pill, ImVec2(pill.x + half, pill.y + px(32)), col(G.p.accent), px(9));
    for (int i = 0; i < 2; i++) {
        ImRect r(x + px(4) + half * i, y + px(4), x + px(4) + half * (i + 1), y + px(36));
        if (hit(i ? "auth.tab.register" : "auth.tab.login", r) && authTab != i) {
            authTab = i;
            authError.clear();
            pass[0] = 0;
            focusField = 1;
            ImGui::ClearActiveID();
        }
        float on = i ? reg : 1 - reg;
        textCentered(r.GetCenter(), mix(G.p.muted, G.p.onAccent, on), i ? "Регистрация" : "Вход", .92f, true);
    }
    y += px(54);

    // быстрый выбор аккаунта
    if (accounts && reg < .5f) {
        float a = 1 - reg * 2;
        float step = px(52), total = std::min(db->user_count, 6) * step;
        float ax = cx - total / 2 + step / 2;
        G.alpha = intro * a;
        for (int i = std::max(0, db->user_count - 6); i < db->user_count; i++) {
            const tv_user &u = db->users[i];
            ImGui::PushID((int)u.id);
            bool hov;
            ImVec2 c(ax, y + px(22));
            if (hit("auth.account", ImRect(c.x - px(23), c.y - px(23), c.x + px(23), c.y + px(23)), &hov)) {
                std::snprintf(email, sizeof email, "%s", u.email);
                authError.clear();
                focusField = 3;
                ImGui::ClearActiveID();
            }
            float hv = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
            if (!std::strcmp(email, u.email)) d->AddCircle(c, px(23), col(G.p.accent), 40, px(2));
            avatar(c, px(18 + 2 * hv), u.name, u.id);
            tooltip(u.email);
            ImGui::PopID();
            ax += step;
        }
        G.alpha = intro;
    }
    y += loginExtra * (1 - reg);

    bool enter = false;
    Icon userIcon = Icon::Users, lockIcon = Icon::Lock, mailIcon = Icon::Send;
    if (field("auth.email", ImRect(x, y, x + iw, y + px(46)), "Электронная почта", email, sizeof email, 0, focusField == 1, &mailIcon))
        focusField = authTab == 1 ? 2 : 3;
    else if (focusField == 1) focusField = 0;
    y += px(56);
    if (reg > .02f) {
        G.alpha = intro * reg;
        ImGui::PushClipRect(ImVec2(x - px(4), y - px(4)), ImVec2(x + iw + px(4), y + px(56) * reg), true);
        bool was = focusField == 2;
        if (field("auth.name", ImRect(x, y, x + iw, y + px(46)), "Как тебя зовут", name, sizeof name, 0, was, &userIcon)) focusField = 3;
        else if (was) focusField = 0;
        ImGui::PopClipRect();
        G.alpha = intro;
    }
    y += px(56) * reg;
    {
        bool was = focusField == 3;
        enter = field("auth.pass", ImRect(x, y, x + iw, y + px(46)), authTab ? "Придумай пароль (от 6 символов)" : "Пароль", pass,
                      sizeof pass, showPass ? 0 : ImGuiInputTextFlags_Password, was, &lockIcon, px(36));
        if (was) focusField = 0;
        if (iconButton("auth.eye", ImVec2(x + iw - px(23), y + px(23)), px(15), showPass ? Icon::EyeOff : Icon::Eye, "Показать пароль"))
            showPass = !showPass;
    }
    y += px(52);

    float since = (float)(ImGui::GetTime() - errorAt);
    if (!authError.empty()) {
        float shake = G.motion && since < .6f ? std::sin(since * 42) * std::exp(-since * 7) * px(10) : 0;
        if (since < .6f) G.busy = true;
        textCentered(ImVec2(cx + shake, y + px(9)), G.p.danger, authError.c_str(), .82f);
    }
    y += px(24);

    if (toggle("auth.remember", ImVec2(x, y), remember)) remember = !remember;
    text(ImVec2(x + px(54), y + px(13) - fs(.9f) / 2), G.p.text, "Не выходить из аккаунта", .9f);
    y += px(40);

    if (button("auth.submit", ImRect(x, y, x + iw, y + px(46)), authTab ? "Создать аккаунт" : "Войти") || enter) submitAuth();
    y += px(58);
    textCentered(ImVec2(cx, y + px(8)), G.p.muted, "Всё хранится только на этом компьютере", .76f);
    G.alpha = 1;
}

void App::drawLock(const ImRect &screen) {
    floatingBackground(screen);
    const tv_user *u = tv_find_user(db, me);
    if (!u) { logout(); return; }
    float intro = easeOut(smoothKey("lock.intro", (int64_t)me, 1.0f, 7));
    float cx = screen.GetCenter().x, w = px(340), y = screen.GetCenter().y - px(180);
    ImRect card(cx - w / 2 - px(20), y - px(24), cx + w / 2 + px(20), y + px(370));
    G.alpha = intro;
    shadow(card, px(22), 1.2f);
    ImGui::GetWindowDrawList()->AddRectFilled(card.Min, card.Max, col(G.p.panel), px(22));
    avatar(ImVec2(cx, y + px(48)), px(44), u->name, u->id);
    textCentered(ImVec2(cx, y + px(116)), G.p.text, u->name, 1.35f, true);
    textCentered(ImVec2(cx, y + px(144)), G.p.muted, "Talvi заперт", .9f);
    Icon lockIcon = Icon::Lock;
    bool refocus = !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0);
    bool enter = field("lock.pass", ImRect(cx - w / 2, y + px(170), cx + w / 2, y + px(216)), "Пароль", unlockPass, sizeof unlockPass,
                       ImGuiInputTextFlags_Password, refocus, &lockIcon);
    if (!authError.empty()) {
        float since = (float)(ImGui::GetTime() - errorAt);
        float shake = G.motion && since < .6f ? std::sin(since * 42) * std::exp(-since * 7) * px(10) : 0;
        textCentered(ImVec2(cx + shake, y + px(233)), G.p.danger, authError.c_str(), .82f);
    }
    if (button("lock.submit", ImRect(cx - w / 2, y + px(250), cx + w / 2, y + px(294)), "Разблокировать") || enter) {
        if (tv_check_password(db, me, unlockPass)) {
            locked = false;
            authError.clear();
            lastInput = ImGui::GetTime();
            focusComposer = chat != 0;
        } else {
            authError = "Неверный пароль";
            errorAt = ImGui::GetTime();
        }
        unlockPass[0] = 0;
        ImGui::ClearActiveID();
    }
    if (button("lock.logout", ImRect(cx - w / 2, y + px(304), cx + w / 2, y + px(344)), "Выйти из аккаунта", Btn::Ghost)) logout();
    G.alpha = 1;
}

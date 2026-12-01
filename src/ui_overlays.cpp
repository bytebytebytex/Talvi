// Всплывающие окна: меню, настройки, новый чат, командная строка и уведомления.
#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

static void title(const ImRect &card, const char *s) { text(ImVec2(card.Min.x + px(24), card.Min.y + px(20)), G.p.text, s, 1.3f, true); }

void App::drawOverlay(const ImRect &screen) {
    float goal = overlayClosing ? 0.0f : 1.0f;
    if (!G.motion) overlayT = goal;
    else overlayT += (goal - overlayT) * (1 - std::exp(-18 * G.dt));
    if (std::fabs(goal - overlayT) < .02f) overlayT = goal;
    else G.busy = true;
    if (overlayClosing && overlayT <= 0) {
        overlay = Overlay::None;
        overlayClosing = false;
        return;
    }
    float e = easeOut(overlayT);

    ImGui::SetNextWindowPos(screen.Min);
    ImGui::SetNextWindowSize(screen.GetSize());
    if (overlayFresh) ImGui::SetNextWindowFocus();
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImDrawList *d = ImGui::GetWindowDrawList();
    G.alpha = 1;
    d->AddRectFilled(screen.Min, screen.Max, col(ImVec4(0, 0, 0, 1), .45f * e));

    Overlay kind = overlay;
    ImRect card;
    float sw = screen.GetWidth(), sh = screen.GetHeight();
    auto centered = [&](float w, float h) {
        w = std::min(px(w), sw - px(32));
        h = std::min(px(h), sh - px(32));
        ImVec2 p(std::floor((sw - w) / 2), std::floor((sh - h) / 2 + (1 - e) * px(30)));
        return ImRect(p, ImVec2(p.x + w, p.y + h));
    };
    switch (kind) {
    case Overlay::Drawer: card = ImRect(-(1 - e) * px(320), 0, -(1 - e) * px(320) + px(310), sh); break;
    case Overlay::Settings: card = centered(660, 680); break;
    case Overlay::NewChat: card = centered(440, 540); break;
    case Overlay::Palette: {
        card = centered(540, 440);
        float dy = card.Min.y - std::floor(sh * .12f + (1 - e) * px(20));
        if (dy > 0) card.Translate(ImVec2(0, -dy));
    } break;
    case Overlay::Confirm: card = centered(420, 210); break;
    default: card = centered(400, 430); break;
    }

    G.alpha = kind == Overlay::Drawer ? 1.0f : e;
    shadow(card, px(20), 1.4f);
    d->AddRectFilled(card.Min, card.Max, col(G.p.panel), kind == Overlay::Drawer ? 0 : px(20));

    bool popupOpen = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
    if (!overlayFresh && !overlayClosing && !popupOpen && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0) &&
        !card.Contains(ImGui::GetIO().MousePos))
        closeOverlay();

    switch (kind) {
    case Overlay::Drawer: drawDrawer(card, e); break;
    case Overlay::Settings: drawSettings(card); break;
    case Overlay::NewChat: drawNewChat(card); break;
    case Overlay::Palette: drawPalette(card); break;
    case Overlay::Confirm: drawConfirm(card); break;
    case Overlay::About: drawAbout(card); break;
    case Overlay::None: break;
    }
    // если внутри открыли другое окно, флаг «только что открыто» нужен ему
    if (overlay == kind) overlayFresh = false;
    G.alpha = 1;
    ImGui::SetScrollX(0);
    ImGui::SetScrollY(0);
    ImGui::End();
}

void App::drawDrawer(const ImRect &r, float) {
    const tv_user *u = tv_find_user(db, me);
    if (!u) return;
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(r.Min, ImVec2(r.Max.x, r.Min.y + px(150)), col(G.p.accent));
    avatar(ImVec2(r.Min.x + px(54), r.Min.y + px(56)), px(32), u->name, u->id);
    d->AddCircle(ImVec2(r.Min.x + px(54), r.Min.y + px(56)), px(33.5f), col(G.p.onAccent, .7f), 48, px(2));
    textClipped(ImVec2(r.Min.x + px(22), r.Min.y + px(100)), r.GetWidth() - px(44), G.p.onAccent, u->name, 1.1f, true);
    textClipped(ImVec2(r.Min.x + px(22), r.Min.y + px(124)), r.GetWidth() - px(44), G.p.onAccent, u->email, .85f, false, .8f);

    float y = r.Min.y + px(160);
    auto item = [&](const char *id, Icon i, const char *label, bool danger = false) {
        ImRect row(r.Min.x + px(8), y, r.Max.x - px(8), y + px(44));
        bool hov;
        bool clicked = hit(id, row, &hov);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20);
        ImVec4 bg = G.p.hover;
        bg.w *= h;
        d->AddRectFilled(row.Min, row.Max, col(bg), px(12));
        ImVec4 c = danger ? G.p.danger : G.p.text;
        icon(i, ImVec2(row.Min.x + px(24) + h * px(3), row.GetCenter().y), px(20), col(danger ? c : mix(G.p.muted, G.p.accent, h)));
        text(ImVec2(row.Min.x + px(52) + h * px(3), row.GetCenter().y - fs(.97f) / 2), c, label, .97f);
        y += px(46);
        return clicked;
    };
    if (item("drawer.new", Icon::Edit, "Новый чат")) open(Overlay::NewChat);
    if (item("drawer.saved", Icon::Bookmark, "Избранное")) { openChat(tv_open_direct(db, me, me)); closeOverlay(); }
    if (item("drawer.settings", Icon::Settings, "Настройки")) { settingsTab = 1; open(Overlay::Settings); }
    if (item("drawer.themes", Icon::Palette, "Темы и шрифты")) { settingsTab = 0; open(Overlay::Settings); }
    if (item("drawer.palette", Icon::Search, "Командная строка")) open(Overlay::Palette);
    if (item("drawer.privacy", set.privacy ? Icon::EyeOff : Icon::Eye, set.privacy ? "Показать тексты" : "Скрыть тексты")) {
        set.privacy = !set.privacy;
        storeSettings();
        closeOverlay();
    }
    if (item("drawer.lock", Icon::Lock, "Запереть")) lock();
    if (item("drawer.about", Icon::Info, "О программе")) open(Overlay::About);
    if (item("drawer.logout", Icon::Logout, "Выйти из аккаунта", true)) logout();
}

void App::drawSettings(const ImRect &card) {
    title(card, "Настройки");
    if (iconButton("settings.close", ImVec2(card.Max.x - px(32), card.Min.y + px(32)), px(17), Icon::Close)) closeOverlay();
    static const char *tabs[] = {"Вид", "Чаты", "Профиль", "Защита"};
    static const char *tabIds[] = {"settings.tab.look", "settings.tab.chats", "settings.tab.profile", "settings.tab.privacy"};
    float x = card.Min.x + px(24), w = card.GetWidth() - px(48), tw = w / 4, ty = card.Min.y + px(62);
    ImDrawList *d = ImGui::GetWindowDrawList();
    float at = smoothKey("settings.underline", 0, (float)settingsTab, 18);
    d->AddRectFilled(ImVec2(card.Min.x, ty + px(39)), ImVec2(card.Max.x, ty + px(39) + 1), col(G.p.border));
    d->AddRectFilled(ImVec2(x + tw * at + px(18), ty + px(36)), ImVec2(x + tw * (at + 1) - px(18), ty + px(40)), col(G.p.accent), px(2));
    for (int i = 0; i < 4; i++) {
        ImRect t(x + tw * i, ty, x + tw * (i + 1), ty + px(38));
        bool hov;
        if (hit(tabIds[i], t, &hov) && settingsTab != i) { settingsTab = i; settingsScroll.reset(); ImGui::ClearActiveID(); }
        textCentered(t.GetCenter(), settingsTab == i ? G.p.accent : hov ? G.p.text : G.p.muted, tabs[i], .95f, true);
    }

    ImRect view(card.Min.x, ty + px(41), card.Max.x, card.Max.y - px(12));
    ImGui::PushClipRect(view.Min, view.Max, true);
    float y = view.Min.y + px(14) - settingsScroll.update(view);
    float h = settingsTab == 0 ? settingsLook(x, y, w) : settingsTab == 1 ? settingsChats(x, y, w)
              : settingsTab == 2 ? settingsProfile(x, y, w) : settingsPrivacy(x, y, w);
    settingsScroll.content = h + px(28);
    settingsScroll.bar("settings.scroll", view);
    ImGui::PopClipRect();
}

static void section(float x, float &y, const char *s) {
    text(ImVec2(x, y), G.p.accent, s, .85f, true);
    y += px(28);
}

float App::settingsLook(float x, float y, float w) {
    float start = y;
    ImDrawList *d = ImGui::GetWindowDrawList();
    section(x, y, "Тема");
    int cols = std::max(2, (int)((w + px(10)) / px(122)));
    float cw = (w - px(10) * (cols - 1)) / cols, ch = px(96);
    int n = 0;
    for (const auto &t : themes()) {
        float cx = x + (n % cols) * (cw + px(10)), cy = y + (n / cols) * (ch + px(10));
        ImRect r(cx, cy, cx + cw, cy + ch);
        bool locked_ = t.secret && !set.secret;
        bool selected = set.theme == t.id;
        bool hov;
        ImGui::PushID(t.id);
        bool clicked = hit((std::string("theme.") + t.id).c_str(), r, &hov);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
        float sel = smooth(ImGui::GetItemID() + 1, selected ? 1.0f : 0.0f);
        ImGui::PopID();
        ImRect q = r;
        q.Translate(ImVec2(0, -h * px(3)));
        if (locked_) {
            d->AddRectFilled(q.Min, q.Max, col(G.p.field), px(12));
            icon(Icon::Lock, ImVec2(q.GetCenter().x, q.GetCenter().y - px(10)), px(22), col(G.p.muted));
            textCentered(ImVec2(q.GetCenter().x, q.Max.y - px(18)), G.p.muted, "Секрет", .8f);
            if (clicked) toast("Секретная тема. Подсказка: загляни в «О программе»");
        } else {
            const Palette &p = t.p;
            d->AddRectFilled(q.Min, q.Max, col(p.bg), px(12));
            d->AddRectFilled(q.Min, ImVec2(q.Min.x + cw * .26f, q.Max.y - px(28)), col(p.panel), px(12), ImDrawFlags_RoundCornersTopLeft);
            for (int i = 0; i < 3; i++) d->AddCircleFilled(ImVec2(q.Min.x + cw * .13f, q.Min.y + px(13 + i * 18)), px(5.5f), col(i ? p.muted : p.accent, .8f));
            d->AddRectFilled(ImVec2(q.Min.x + cw * .33f, q.Min.y + px(12)), ImVec2(q.Min.x + cw * .75f, q.Min.y + px(28)), col(p.bubbleIn), px(7));
            d->AddRectFilled(ImVec2(q.Min.x + cw * .45f, q.Min.y + px(36)), ImVec2(q.Max.x - px(8), q.Min.y + px(54)), col(p.bubbleOut), px(7));
            d->AddRectFilled(ImVec2(q.Min.x, q.Max.y - px(28)), q.Max, col(p.panel), px(12), ImDrawFlags_RoundCornersBottom);
            textCentered(ImVec2(q.GetCenter().x, q.Max.y - px(14)), p.text, t.name, .8f, true);
            if (clicked) { set.theme = t.id; set.accent = 0; storeSettings(); }
        }
        d->AddRect(q.Min, q.Max, col(mix(G.p.border, G.p.accent, sel)), px(12), px(1 + sel * 1.6f));
        n++;
    }
    y += ((n + cols - 1) / cols) * (ch + px(10)) + px(12);

    section(x, y, "Цвет акцента");
    float ax = x + px(16);
    for (int i = 0; i <= 8; i++) {
        int value = i == 8 ? -1 : i;
        ImVec2 c(ax, y + px(16));
        ImGui::PushID(i);
        bool hov;
        bool clicked = hit(("accent." + std::to_string(value)).c_str(), ImRect(c.x - px(16), c.y - px(16), c.x + px(16), c.y + px(16)), &hov);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
        float sel = smooth(ImGui::GetItemID() + 1, set.accent == value ? 1.0f : 0.0f);
        ImGui::PopID();
        ImVec4 color = i == 0 ? themeById(set.theme).p.accent : i == 8 ? ImVec4(set.custom[0], set.custom[1], set.custom[2], 1) : ACCENTS[i];
        d->AddCircleFilled(c, px(12 + h * 1.5f), col(color), 32);
        if (i == 0) textCentered(c, themeById(set.theme).p.onAccent, "А", .8f, true);
        if (i == 8) icon(Icon::Plus, c, px(14), col(luminance(color) > .65f ? rgb(0x14161A) : rgb(0xFFFFFF)));
        if (sel > .02f) d->AddCircle(c, px(12) + sel * px(4.5f), col(color, sel), 40, px(2));
        tooltip(i == 0 ? "Как в теме" : i == 8 ? "Свой цвет" : "Готовый цвет");
        if (clicked) {
            set.accent = value;
            storeSettings();
            if (value < 0) ImGui::OpenPopup("##picker");
        }
        ax += px(42);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12), px(12)));
    if (ImGui::BeginPopup("##picker")) {
        ImGui::SetNextItemWidth(px(220));
        if (ImGui::ColorPicker3("##color", set.custom, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoSmallPreview)) storeSettings();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    y += px(52);

    section(x, y, "Фон чата");
    static const char *walls[] = {"Чистый", "Точки", "Волны", "Фигурки", "Клетка"};
    ImVec2 cur(x, y);
    for (int i = 0; i < 5; i++)
        if (chip(("wall." + std::to_string(i)).c_str(), cur, walls[i], set.wallpaper == i)) { set.wallpaper = i; storeSettings(); }
    y += px(52);

    section(x, y, "Шрифт");
    for (const auto &f : fonts) {
        ImRect r(x - px(8), y, x + w + px(8), y + px(44));
        bool hov;
        ImGui::PushID(f.name.c_str());
        bool clicked = hit(("font." + f.name).c_str(), r, &hov);
        bool selected = G.face == &f;
        float h = smooth(ImGui::GetItemID(), hov || selected ? 1.0f : 0.0f);
        ImGui::PopID();
        ImVec4 bg = selected ? ImVec4(G.p.accent.x, G.p.accent.y, G.p.accent.z, .15f) : G.p.hover;
        bg.w *= h;
        d->AddRectFilled(r.Min, r.Max, col(bg), px(11));
        float ty = r.GetCenter().y - fs(1) / 2;
        d->AddText(f.bold, fs(1), ImVec2(x + px(4), ty), col(G.p.text), f.name.c_str());
        float nameW = std::max(px(170), f.bold->CalcTextSizeA(fs(1), FLT_MAX, 0, f.name.c_str()).x + px(24));
        ImGui::PushClipRect(ImVec2(x + nameW, r.Min.y), ImVec2(x + w - px(34), r.Max.y), true);
        d->AddText(f.regular, fs(.95f), ImVec2(x + nameW, ty + px(1)), col(G.p.muted), "Съешь ещё этих мягких булок");
        ImGui::PopClipRect();
        if (selected) icon(Icon::Check, ImVec2(x + w - px(14), r.GetCenter().y), px(18), col(G.p.accent), px(2.2f));
        if (clicked) { set.font = f.name; storeSettings(); }
        y += px(46);
    }
    y += px(6);
    float half = (w - px(10)) / 2;
    if (button("font.folder", ImRect(x, y, x + half, y + px(38)), "Папка своих шрифтов", Btn::Soft)) openFolder(dataDir + "fonts");
    if (button("font.reload", ImRect(x + half + px(10), y, x + w, y + px(38)), "Обновить список", Btn::Soft)) wantFontReload = true;
    y += px(46);
    text(ImVec2(x, y), G.p.muted, "Положи в эту папку файлы .ttf или .otf и нажми «Обновить список».", .8f, false, w);
    y += textSize("Положи в эту папку файлы .ttf или .otf и нажми «Обновить список».", .8f, false, w).y + px(20);

    auto slide = [&](const char *id, const char *label, float *v, float mn, float mx) {
        section(x, y, (std::string(label) + ": " + std::to_string((int)*v)).c_str());
        if (slider(id, ImRect(x, y - px(4), x + w, y + px(24)), v, mn, mx)) storeSettings();
        y += px(44);
    };
    slide("size.font", "Размер текста", &set.fontSize, 13, 22);
    slide("size.radius", "Скругление сообщений", &set.radius, 2, 22);

    section(x, y, "Как это выглядит");
    float ph = fs(1) * 2 + px(86);
    ImRect pv(x, y, x + w, y + ph);
    ImGui::PushClipRect(pv.Min, pv.Max, true);
    drawBackground(pv);
    float rad = std::min(px(set.radius), (fs(1) + px(18)) / 2);
    auto bubble = [&](const char *s, bool own, float by) {
        float bw = textSize(s).x + px(28);
        float bx = own ? pv.Max.x - bw - px(14) : pv.Min.x + px(14);
        d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + fs(1) + px(18)), col(own ? G.p.bubbleOut : G.p.bubbleIn), rad);
        text(ImVec2(bx + px(14), by + px(9)), own ? G.p.textOut : G.p.text, s);
    };
    bubble("Ну как тебе новый вид?", false, y + px(20));
    bubble("Очень уютно!", true, y + px(46) + fs(1) + px(8));
    ImGui::PopClipRect();
    y += ph;
    return y - start;
}

float App::settingsChats(float x, float y, float w) {
    float start = y;
    auto row = [&](const char *id, const char *label, const char *hint, bool &value) {
        text(ImVec2(x, y + px(2)), G.p.text, label, 1);
        text(ImVec2(x, y + px(4) + fs(1)), G.p.muted, hint, .82f, false, w - px(66));
        float h = textSize(hint, .82f, false, w - px(66)).y;
        if (toggle(id, ImVec2(x + w - px(44), y + px(8)), value)) { value = !value; storeSettings(); }
        y += fs(1) + h + px(26);
    };
    row("opt.enter", "Отправка по Enter", "Если выключить, отправлять будет Ctrl+Enter, а Enter начнёт новую строку.", set.enterSends);
    row("opt.compact", "Компактный вид", "Меньше отступы в списке чатов и в сообщениях.", set.compact);
    row("opt.anim", "Анимации", "Плавные переходы. Выключи на слабом компьютере.", set.animations);
    return y - start;
}

float App::settingsProfile(float x, float y, float w) {
    float start = y;
    const tv_user *u = tv_find_user(db, me);
    if (!u) return 0;
    avatar(ImVec2(x + w / 2, y + px(40)), px(40), u->name, u->id);
    textCentered(ImVec2(x + w / 2, y + px(98)), G.p.muted, u->email, .9f);
    y += px(124);
    section(x, y, "Имя");
    bool enter = field("profile.name", ImRect(x, y, x + w - px(140), y + px(44)), "Имя", profileName, sizeof profileName);
    if (button("profile.save", ImRect(x + w - px(130), y, x + w, y + px(44)), "Сохранить") || enter) {
        if (tv_set_name(db, me, profileName) == TV_OK) toast("Имя сохранено");
        else toast("Имя не может быть пустым");
    }
    y += px(64);
    section(x, y, "Сменить пароль");
    field("profile.old", ImRect(x, y, x + w, y + px(44)), "Старый пароль", oldPass, sizeof oldPass, ImGuiInputTextFlags_Password);
    y += px(52);
    bool go = field("profile.new", ImRect(x, y, x + w, y + px(44)), "Новый пароль (от 6 символов)", newPass, sizeof newPass, ImGuiInputTextFlags_Password);
    y += px(52);
    if (button("profile.pass", ImRect(x, y, x + w, y + px(42)), "Изменить пароль", Btn::Soft) || go) {
        uint8_t salt[16];
        randomBytes(salt, sizeof salt);
        if (tv_set_password(db, me, oldPass, newPass, salt) == TV_OK) {
            toast("Пароль изменён");
            oldPass[0] = newPass[0] = 0;
            ImGui::ClearActiveID();
        } else toast("Проверь старый пароль и длину нового");
    }
    y += px(66);
    section(x, y, "Данные");
    text(ImVec2(x, y), G.p.muted, dataDir.c_str(), .8f, false, w);
    y += textSize(dataDir.c_str(), .8f, false, w).y + px(10);
    if (button("profile.folder", ImRect(x, y, x + w, y + px(42)), "Открыть папку с данными", Btn::Soft)) { save(); openFolder(dataDir); }
    y += px(52);
    if (button("profile.logout", ImRect(x, y, x + w, y + px(42)), "Выйти из аккаунта", Btn::Danger)) logout();
    y += px(42);
    return y - start;
}

float App::settingsPrivacy(float x, float y, float w) {
    float start = y;
    text(ImVec2(x, y + px(2)), G.p.text, "Режим от посторонних глаз");
    const char *hint = "Тексты сообщений скрыты, пока не наведёшь мышку. Быстро: Ctrl+B.";
    text(ImVec2(x, y + px(4) + fs(1)), G.p.muted, hint, .82f, false, w - px(66));
    if (toggle("opt.privacy", ImVec2(x + w - px(44), y + px(8)), set.privacy)) { set.privacy = !set.privacy; storeSettings(); }
    y += fs(1) + textSize(hint, .82f, false, w - px(66)).y + px(28);
    section(x, y, "Запирать, если отошёл");
    static const int mins[] = {0, 1, 5, 15};
    static const char *labels[] = {"Никогда", "1 мин", "5 мин", "15 мин"};
    ImVec2 cur(x, y);
    for (int i = 0; i < 4; i++)
        if (chip(("lockafter." + std::to_string(mins[i])).c_str(), cur, labels[i], set.autolock == mins[i])) { set.autolock = mins[i]; storeSettings(); }
    y += px(48);
    if (button("privacy.lock", ImRect(x, y, x + w, y + px(42)), "Запереть сейчас (Ctrl+L)", Btn::Soft)) lock();
    y += px(62);
    section(x, y, "Честно о защите");
    const char *note = "Пароли хранятся только в виде хэша. Но сами переписки лежат на диске без шифрования: замок защищает "
                       "от любопытного взгляда, а не от того, у кого есть доступ к твоим файлам. Интернет программа не использует.";
    text(ImVec2(x, y), G.p.muted, note, .88f, false, w);
    y += textSize(note, .88f, false, w).y;
    return y - start;
}

void App::drawNewChat(const ImRect &card) {
    title(card, "Новый чат");
    if (iconButton("newchat.close", ImVec2(card.Max.x - px(32), card.Min.y + px(32)), px(17), Icon::Close)) closeOverlay();
    float x = card.Min.x + px(24), w = card.GetWidth() - px(48), y = card.Min.y + px(66);
    ImVec2 cur(x, y);
    if (chip("newchat.direct", cur, "Личный чат", newChatTab == 0)) newChatTab = 0;
    if (chip("newchat.group", cur, "Группа", newChatTab == 1)) newChatTab = 1;
    y += px(48);

    std::vector<const tv_user *> others;
    for (int i = 0; i < db->user_count; i++) if (db->users[i].id != me) others.push_back(&db->users[i]);
    if (others.empty()) {
        float cx = card.GetCenter().x;
        icon(Icon::Users, ImVec2(cx, y + px(70)), px(60), col(G.p.muted));
        textCentered(ImVec2(cx, y + px(138)), G.p.text, "Пока здесь только ты", 1.1f, true);
        textCentered(ImVec2(cx, y + px(170)), G.p.muted, "Программа работает без сервера, поэтому", .88f);
        textCentered(ImVec2(cx, y + px(190)), G.p.muted, "собеседники — другие аккаунты на этом компьютере.", .88f);
        if (button("newchat.register", ImRect(x + px(20), y + px(224), x + w - px(20), y + px(268)), "Создать ещё один аккаунт")) {
            logout();
            authTab = 1;
            focusField = 1;
        }
        return;
    }

    bool group = newChatTab == 1;
    float bottom = card.Max.y - px(16);
    if (group) {
        Icon users = Icon::Users;
        field("newchat.name", ImRect(x, y, x + w, y + px(44)), "Название группы", groupName, sizeof groupName, 0, false, &users);
        y += px(54);
        bottom -= px(54);
    }
    ImRect view(card.Min.x + px(12), y, card.Max.x - px(12), bottom);
    ImGui::PushClipRect(view.Min, view.Max, true);
    float ry = view.Min.y - pickScroll.update(view);
    int64_t openWith = 0;
    for (const tv_user *u : others) {
        ImRect r(view.Min.x, ry, view.Max.x, ry + px(58));
        auto it = std::find(groupPick.begin(), groupPick.end(), u->id);
        bool picked = it != groupPick.end(), hov;
        ImGui::PushID((int)u->id);
        bool clicked = hit("newchat.user", r, &hov);
        mark(std::string("user:") + u->email, r);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20);
        float on = smooth(ImGui::GetItemID() + 1, picked ? 1.0f : 0.0f, 18);
        ImGui::PopID();
        ImDrawList *d = ImGui::GetWindowDrawList();
        ImVec4 bg = G.p.hover;
        bg.w *= h;
        d->AddRectFilled(r.Min, r.Max, col(bg), px(12));
        avatar(ImVec2(r.Min.x + px(34), r.GetCenter().y), px(21), u->name, u->id);
        textClipped(ImVec2(r.Min.x + px(66), r.GetCenter().y - fs(1) - px(1)), r.GetWidth() - px(120), G.p.text, u->name, 1, true);
        textClipped(ImVec2(r.Min.x + px(66), r.GetCenter().y + px(3)), r.GetWidth() - px(120), G.p.muted, u->email, .84f);
        if (group) {
            ImVec2 c(r.Max.x - px(28), r.GetCenter().y);
            d->AddCircle(c, px(11), col(mix(G.p.muted, G.p.accent, on)), 28, px(1.6f));
            if (on > .03f) {
                d->AddCircleFilled(c, px(11) * on, col(G.p.accent), 28);
                icon(Icon::Check, c, px(14) * on, col(G.p.onAccent), px(2));
            }
        }
        if (clicked) {
            if (!group) openWith = u->id;
            else if (picked) groupPick.erase(it);
            else groupPick.push_back(u->id);
        }
        ry += px(60);
    }
    pickScroll.content = others.size() * px(60);
    pickScroll.bar("newchat.scroll", view);
    ImGui::PopClipRect();
    if (openWith) {
        int64_t id = tv_open_direct(db, me, openWith);
        closeOverlay();
        openChat(id);
    }
    if (group) {
        std::string label = "Создать группу" + (groupPick.empty() ? std::string() : " (" + std::to_string(groupPick.size() + 1) + ")");
        if (button("newchat.create", ImRect(x, card.Max.y - px(58), x + w, card.Max.y - px(14)), label.c_str())) {
            int64_t id = groupPick.empty() ? 0 : tv_create_group(db, groupName, me, groupPick.data(), (int)groupPick.size());
            if (id) { closeOverlay(); openChat(id); }
            else toast(groupPick.empty() ? "Отметь хотя бы одного участника" : "Придумай название группы");
        }
    }
}

void App::drawPalette(const ImRect &card) {
    float x = card.Min.x + px(14), w = card.GetWidth() - px(28);
    Icon lens = Icon::Search;
    bool enter = field("palette.query", ImRect(x, card.Min.y + px(14), x + w, card.Min.y + px(60)), "Что сделать? Чат, тема, команда…",
                       query, sizeof query, 0, overlayFresh || !ImGui::IsAnyItemActive(), &lens);

    struct Command { Icon i; std::string label; std::function<void()> run; };
    std::vector<Command> all;
    for (const tv_chat *c : sortedChats()) {
        int64_t id = c->id;
        all.push_back({Icon::Send, "Открыть: " + chatTitle(*c), [this, id] { openChat(id); closeOverlay(); }});
    }
    all.push_back({Icon::Edit, "Новый чат", [this] { open(Overlay::NewChat); }});
    all.push_back({Icon::Settings, "Настройки", [this] { settingsTab = 0; open(Overlay::Settings); }});
    all.push_back({Icon::Lock, "Запереть", [this] { lock(); }});
    all.push_back({Icon::Eye, "Скрыть или показать тексты", [this] { set.privacy = !set.privacy; storeSettings(); closeOverlay(); }});
    all.push_back({Icon::Settings, "Включить или выключить анимации", [this] { set.animations = !set.animations; storeSettings(); closeOverlay(); }});
    for (const auto &t : themes()) {
        if (t.secret && !set.secret) continue;
        std::string id = t.id;
        all.push_back({Icon::Palette, std::string("Тема: ") + t.name, [this, id] { set.theme = id; set.accent = 0; storeSettings(); }});
    }
    all.push_back({Icon::Info, "О программе", [this] { open(Overlay::About); }});
    all.push_back({Icon::Logout, "Выйти из аккаунта", [this] { logout(); }});

    std::string q = utf8Lower(query);
    std::vector<Command *> found;
    for (auto &c : all) if (utf8Lower(c.label).find(q) != std::string::npos) found.push_back(&c);
    int n = (int)found.size();
    static std::string lastQuery;
    if (q != lastQuery || overlayFresh) { lastQuery = q; paletteSel = 0; pickScroll.reset(); }
    int moved = 0;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) moved = 1;
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) moved = -1;
    if (n) paletteSel = (std::clamp(paletteSel, 0, n - 1) + moved + n) % n;

    ImRect view(card.Min.x + px(8), card.Min.y + px(70), card.Max.x - px(8), card.Max.y - px(10));
    float rh = px(40);
    pickScroll.content = n * rh;
    if (moved) {
        float top = paletteSel * rh;
        if (top < pickScroll.target) pickScroll.target = top;
        if (top + rh > pickScroll.target + view.GetHeight()) pickScroll.target = top + rh - view.GetHeight();
    }
    ImGui::PushClipRect(view.Min, view.Max, true);
    float y = view.Min.y - pickScroll.update(view);
    Command *run = nullptr;
    ImDrawList *d = ImGui::GetWindowDrawList();
    for (int i = 0; i < n; i++, y += rh) {
        if (y > view.Max.y || y + rh < view.Min.y) continue;
        ImRect r(view.Min.x, y, view.Max.x, y + rh - px(2));
        ImGui::PushID(i);
        bool hov;
        if (hit("palette.item", r, &hov)) run = found[i];
        ImGui::PopID();
        if (hov && (ImGui::GetIO().MouseDelta.x || ImGui::GetIO().MouseDelta.y)) paletteSel = i;
        if (i == paletteSel) d->AddRectFilled(r.Min, r.Max, col(G.p.accent, .16f), px(10));
        icon(found[i]->i, ImVec2(r.Min.x + px(22), r.GetCenter().y), px(17), col(i == paletteSel ? G.p.accent : G.p.muted));
        textClipped(ImVec2(r.Min.x + px(44), r.GetCenter().y - fs(.95f) / 2), r.GetWidth() - px(54), G.p.text, found[i]->label.c_str(), .95f);
    }
    if (!n) textCentered(ImVec2(view.GetCenter().x, view.Min.y + px(40)), G.p.muted, "Нет такой команды");
    pickScroll.bar("palette.scroll", view);
    ImGui::PopClipRect();
    if (enter && n) run = found[paletteSel];
    if (run) {
        run->run();
        if (overlay == Overlay::Palette) closeOverlay();
    }
}

void App::drawConfirm(const ImRect &card) {
    title(card, confirmTitle.c_str());
    float x = card.Min.x + px(24), w = card.GetWidth() - px(48);
    text(ImVec2(x, card.Min.y + px(64)), G.p.muted, confirmText.c_str(), .95f, false, w);
    float bw = (w - px(10)) / 2, by = card.Max.y - px(64);
    if (button("confirm.cancel", ImRect(x, by, x + bw, by + px(42)), "Отмена", Btn::Soft) && !overlayClosing) closeOverlay();
    if (button("confirm.ok", ImRect(x + bw + px(10), by, x + w, by + px(42)), confirmButton.c_str(), Btn::Danger) && !overlayClosing) {
        if (confirmAction) confirmAction();
        confirmAction = nullptr;
        closeOverlay();
    }
}

void App::drawAbout(const ImRect &card) {
    if (iconButton("about.close", ImVec2(card.Max.x - px(30), card.Min.y + px(30)), px(17), Icon::Close)) closeOverlay();
    float cx = card.GetCenter().x, y = card.Min.y;
    logo(ImVec2(cx, y + px(84)), px(88));
    textCentered(ImVec2(cx, y + px(158)), G.p.text, APP_NAME, 1.6f, true);
    std::string ver = std::string("версия ") + APP_VERSION;
    ImRect vr(cx - px(70), y + px(176), cx + px(70), y + px(204));
    if (hit("about.version", vr)) {
        versionTaps++;
        if (versionTaps >= 7) { versionTaps = 0; unlockSecretTheme(); }
    }
    textCentered(vr.GetCenter(), G.p.muted, ver.c_str(), .9f);
    if (versionTaps >= 3) textCentered(ImVec2(cx, y + px(214)), G.p.accent, ("Ещё " + std::to_string(7 - versionTaps) + "…").c_str(), .8f);
    const char *lines[] = {"Свой мессенджер на C и C++.", "Работает без интернета и без сервера:",
                           "всё хранится на этом компьютере.", "", "Dear ImGui и SDL 3.", "Шрифты под лицензией OFL."};
    float ly = y + px(244);
    for (const char *l : lines) {
        textCentered(ImVec2(cx, ly), G.p.muted, l, .9f);
        ly += px(l[0] ? 23.0f : 12.0f);
    }
}

void App::drawToasts(const ImRect &screen) {
    ImDrawList *d = ImGui::GetForegroundDrawList();
    double now = ImGui::GetTime();
    ImFont *font = G.face->regular;
    float size = fs(.9f), y = screen.Max.y - px(96);
    for (int i = (int)toasts.size() - 1; i >= 0; i--) {
        float age = (float)(now - toasts[i].born);
        if (age > 3.4f) { toasts.erase(toasts.begin() + i); continue; }
        float in = G.motion ? easeOut(age / .35f) : 1.0f, out = G.motion ? std::clamp((3.4f - age) / .35f, 0.0f, 1.0f) : 1.0f;
        float a = in * out;
        float wrap = std::min(px(460), screen.GetWidth() - px(60));
        ImVec2 z = font->CalcTextSizeA(size, FLT_MAX, wrap, toasts[i].text.c_str());
        float yy = y - z.y + (1 - in) * px(40);
        ImVec2 p0(screen.GetCenter().x - z.x / 2 - px(18), yy - px(11)), p1(screen.GetCenter().x + z.x / 2 + px(18), yy + z.y + px(11));
        ImVec4 bg = mix(G.p.text, G.p.panel, .08f);
        d->AddRectFilled(ImVec2(p0.x, p0.y + px(4)), ImVec2(p1.x, p1.y + px(4)), col(ImVec4(0, 0, 0, 1), .18f * a), px(14));
        d->AddRectFilled(p0, p1, col(bg, a), px(14));
        d->AddText(font, size, ImVec2(p0.x + px(18), yy), col(G.p.panel, a), toasts[i].text.c_str(), nullptr, wrap);
        y = p0.y - px(16);
    }
    float dt = std::min(ImGui::GetIO().DeltaTime, 1.0f / 30);
    for (size_t i = 0; i < confetti.size();) {
        Particle &p = confetti[i];
        p.life -= dt;
        p.pos.x += (p.vel.x + std::sin(p.spin) * px(30)) * dt;
        p.pos.y += p.vel.y * dt;
        p.vel.y += px(120) * dt;
        p.spin += dt * 7;
        if (p.life <= 0 || p.pos.y > screen.Max.y + px(20)) { confetti.erase(confetti.begin() + i); continue; }
        ImVec2 ax(std::cos(p.spin) * p.size, std::sin(p.spin) * p.size), ay(-ax.y * .5f, ax.x * .5f);
        d->AddQuadFilled(ImVec2(p.pos.x - ax.x - ay.x, p.pos.y - ax.y - ay.y), ImVec2(p.pos.x + ax.x - ay.x, p.pos.y + ax.y - ay.y),
                         ImVec2(p.pos.x + ax.x + ay.x, p.pos.y + ax.y + ay.y), ImVec2(p.pos.x - ax.x + ay.x, p.pos.y - ax.y + ay.y),
                         (p.color & 0x00FFFFFF) | ((ImU32)(255 * std::clamp(p.life, 0.0f, 1.0f)) << 24));
        i++;
    }
}

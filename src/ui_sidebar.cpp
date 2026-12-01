// Главный экран и список чатов.
#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

void App::drawMain(const ImRect &screen) {
    float side = std::floor(std::clamp(screen.GetWidth() * .31f, px(280), px(370)));
    ImRect left(screen.Min, ImVec2(screen.Min.x + side, screen.Max.y));
    ImRect right(ImVec2(left.Max.x, screen.Min.y), screen.Max);
    if (chat && !tv_find_member(tv_find_chat(db, chat), me)) chat = 0;
    if (chat) drawChat(right); else drawEmpty(right);
    drawSidebar(left);
}

void App::drawEmpty(const ImRect &r) {
    drawBackground(r);
    ImVec2 c = r.GetCenter();
    float bob = G.motion ? (float)std::sin(ImGui::GetTime() * 1.4) * px(4) : 0;
    ImRect card(c.x - px(190), c.y - px(170), c.x + px(190), c.y + px(165));
    shadow(card, px(22), .8f);
    ImGui::GetWindowDrawList()->AddRectFilled(card.Min, card.Max, col(G.p.panel, .94f), px(22));
    logo(ImVec2(c.x, c.y - px(100) + bob), px(76));
    textCentered(ImVec2(c.x, c.y - px(32)), G.p.text, "Выбери чат слева", 1.25f, true);
    textCentered(ImVec2(c.x, c.y - px(4)), G.p.muted, "или начни новый кнопкой с карандашом", .9f);
    static const char *keys[][2] = {{"Ctrl + K", "командная строка"}, {"Ctrl + N", "новый чат"},
                                    {"Ctrl + L", "запереть"}, {"Ctrl + B", "скрыть тексты"}};
    for (int i = 0; i < 4; i++) {
        float y = c.y + px(36 + i * 29);
        ImRect k(c.x - px(126), y - px(11), c.x - px(40), y + px(11));
        ImGui::GetWindowDrawList()->AddRectFilled(k.Min, k.Max, col(G.p.field), px(7));
        textCentered(k.GetCenter(), G.p.text, keys[i][0], .76f, true);
        text(ImVec2(c.x - px(24), y - fs(.85f) / 2), G.p.muted, keys[i][1], .85f);
    }
}

void App::drawSidebar(const ImRect &r) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(r.Min, r.Max, col(G.p.panel));
    d->AddRectFilled(ImVec2(r.Max.x - 1, r.Min.y), r.Max, col(G.p.border));

    if (iconButton("side.menu", ImVec2(r.Min.x + px(30), r.Min.y + px(32)), px(19), Icon::Menu, "Меню")) open(Overlay::Drawer);
    Icon lens = Icon::Search;
    ImRect sr(r.Min.x + px(58), r.Min.y + px(12), r.Max.x - px(12), r.Min.y + px(52));
    field("side.search", sr, "Поиск", search, sizeof search, 0, false, &lens, search[0] ? px(30) : 0);
    if (search[0] && iconButton("side.clear", ImVec2(sr.Max.x - px(19), sr.GetCenter().y), px(13), Icon::Close)) {
        search[0] = 0;
        ImGui::ClearActiveID();
    }

    ImRect view(r.Min.x, r.Min.y + px(64), r.Max.x - 1, r.Max.y);
    ImGui::PushClipRect(view.Min, view.Max, true);
    ImGuiIO &io = ImGui::GetIO();
    float rowH = px(set.compact ? 60.0f : 70.0f);
    float scroll = listScroll.update(view);
    float top = view.Min.y - scroll;
    bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

    // строка списка: фон, подсветка, клик
    auto row = [&](const char *id, float y, bool selected, bool *rightClicked) {
        ImRect rr(r.Min.x + px(8), y + px(2), r.Max.x - px(9), y + rowH - px(2));
        bool hov;
        ImGui::SetNextItemAllowOverlap();
        bool clicked = hit(id, rr, &hov);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20);
        ImVec4 bg = G.p.hover;
        bg.w *= selected ? 0 : h;
        d->AddRectFilled(rr.Min, rr.Max, col(bg), px(14));
        if (rightClicked) *rightClicked = hov && windowHovered && ImGui::IsMouseClicked(1);
        return clicked;
    };

    if (!search[0]) {
        std::vector<const tv_chat *> chats = sortedChats();
        // подсветка выбранного чата плавно переезжает
        for (size_t i = 0; i < chats.size(); i++)
            if (chats[i]->id == chat) {
                float sy = smoothKey("side.sel", me, (float)i * rowH, 20);
                ImVec2 a(r.Min.x + px(8), top + px(4) + sy + px(2)), b(r.Max.x - px(9), top + px(4) + sy + rowH - px(2));
                d->AddRectFilled(a, b, col(G.p.accent, .15f), px(14));
                d->AddRectFilled(ImVec2(a.x, a.y + px(16)), ImVec2(a.x + px(4), b.y - px(16)), col(G.p.accent), px(2));
            }
        int64_t openId = 0, menuId = 0;
        for (size_t i = 0; i < chats.size(); i++) {
            const tv_chat &c = *chats[i];
            float y = top + px(4) + smoothKey("side.rowy", c.id * 131 + me, (float)i * rowH, 14);
            if (y > view.Max.y || y + rowH < view.Min.y) continue;
            ImGui::PushID((int)c.id);
            bool right = false;
            if (row("side.chat", y, c.id == chat, &right)) openId = c.id;
            mark("chat:" + chatTitle(c), ImRect(r.Min.x + px(8), y, r.Max.x - px(9), y + rowH));
            if (right && view.Contains(io.MousePos)) menuId = c.id;

            const tv_member *m = tv_find_member(&c, me);
            const tv_msg *last = tv_last_msg(db, c.id);
            float ar = px(set.compact ? 20.0f : 24.0f), cy = y + rowH / 2;
            chatAvatar(c, ImVec2(r.Min.x + px(20) + ar, cy), ar);
            float tx = r.Min.x + px(32) + ar * 2, right_x = r.Max.x - px(20);
            float line1 = cy - fs(1) - px(1), line2 = cy + px(3);
            std::string when = last ? listTime(last->time) : "";
            float wt = textSize(when.c_str(), .76f).x;
            text(ImVec2(right_x - wt, line1 + px(2)), G.p.muted, when.c_str(), .76f);
            textClipped(ImVec2(tx, line1), right_x - tx - wt - px(8), G.p.text, chatTitle(c).c_str(), 1.0f, true);

            int unread = c.id == chat ? 0 : tv_unread(db, c.id, me);
            float badge = smoothKey("side.badge", c.id * 131 + me, unread ? 1.0f : 0.0f, 16);
            float reserve = 0;
            if (badge > .05f) {
                std::string n = unread > 99 ? "99+" : std::to_string(std::max(unread, 1));
                float bw = std::max(px(21), textSize(n.c_str(), .76f, true).x + px(12)) * badge, bh = px(21) * badge;
                ImVec2 bc(right_x - bw / 2, line2 + fs(.9f) / 2);
                d->AddRectFilled(ImVec2(bc.x - bw / 2, bc.y - bh / 2), ImVec2(bc.x + bw / 2, bc.y + bh / 2), col(G.p.accent), bh / 2);
                if (badge > .6f) textCentered(bc, G.p.onAccent, n.c_str(), .76f, true);
                reserve = bw + px(8);
            } else if (m && m->pinned) {
                icon(Icon::Pin, ImVec2(right_x - px(8), line2 + fs(.9f) / 2), px(15), col(G.p.muted));
                reserve = px(24);
            }

            std::string prefix, preview;
            ImVec4 prefixColor = G.p.accent;
            if (m && m->draft[0] && c.id != chat) {
                prefix = "Черновик: ";
                prefixColor = G.p.danger;
                preview = m->draft;
            } else if (last) {
                preview = last->text;
                if (last->author == me && c.kind != TV_SAVED) prefix = "Вы: ";
                else if (c.kind == TV_GROUP) prefix = userName(last->author) + ": ";
            } else preview = "Пока нет сообщений";
            if (set.privacy && (last || !prefix.empty())) preview = "••••••••";
            float pw = prefix.empty() ? 0 : std::min(textSize(prefix.c_str(), .88f).x, (right_x - tx) * .55f);
            if (pw > 0) textClipped(ImVec2(tx, line2), pw + 1, prefixColor, prefix.c_str(), .88f);
            textClipped(ImVec2(tx + pw, line2), right_x - tx - pw - reserve, G.p.muted, preview.c_str(), .88f);
            ImGui::PopID();
        }
        if (openId) openChat(openId);
        if (menuId) { menuChat = menuId; pendingPopup = "##chatmenu"; }
        listScroll.content = chats.size() * rowH + px(90);
    } else {
        std::string q = utf8Lower(search);
        float y = top + px(4);
        int found = 0;
        auto header = [&](const char *s) {
            text(ImVec2(r.Min.x + px(20), y + px(8)), G.p.accent, s, .8f, true);
            y += px(32);
        };
        int64_t openId = 0, openMsg = 0, openUser = 0;
        auto person = [&](const tv_chat *c, const tv_user *u, const std::string &title, const std::string &sub) {
            ImGui::PushID(c ? (int)c->id : -(int)u->id);
            if (row("search.item", y, false, nullptr)) { if (c) openId = c->id; else openUser = u->id; }
            mark("found:" + title, ImRect(r.Min.x + px(8), y, r.Max.x - px(9), y + rowH));
            ImVec2 ac(r.Min.x + px(42), y + rowH / 2);
            if (c) chatAvatar(*c, ac, px(22)); else avatar(ac, px(22), u->name, u->id);
            textClipped(ImVec2(r.Min.x + px(76), ac.y - fs(1) - px(1)), r.GetWidth() - px(96), G.p.text, title.c_str(), 1, true);
            textClipped(ImVec2(r.Min.x + px(76), ac.y + px(3)), r.GetWidth() - px(96), G.p.muted, sub.c_str(), .85f);
            ImGui::PopID();
            y += rowH;
            found++;
        };
        std::vector<const tv_chat *> chats = sortedChats();
        bool shownHeader = false;
        for (const tv_chat *c : chats)
            if (utf8Lower(chatTitle(*c) + " " + chatSubtitle(*c)).find(q) != std::string::npos) {
                if (!shownHeader) { header("ЧАТЫ"); shownHeader = true; }
                person(c, nullptr, chatTitle(*c), chatSubtitle(*c));
            }
        shownHeader = false;
        for (int i = 0; i < db->user_count; i++) {
            const tv_user &u = db->users[i];
            if (u.id == me || utf8Lower(std::string(u.name) + " " + u.email).find(q) == std::string::npos) continue;
            bool have = false;
            for (const tv_chat *c : chats) if (c->kind == TV_DIRECT && tv_find_member(c, u.id)) have = true;
            if (have) continue;
            if (!shownHeader) { header("ЛЮДИ"); shownHeader = true; }
            person(nullptr, &u, u.name, u.email);
        }
        shownHeader = false;
        int hits = 0;
        for (int i = db->msg_count - 1; i >= 0 && hits < 40; i--) {
            const tv_msg &m = db->msgs[i];
            const tv_chat *c = tv_find_chat(db, m.chat);
            if (!tv_find_member(c, me) || utf8Lower(m.text).find(q) == std::string::npos) continue;
            if (!shownHeader) { header("СООБЩЕНИЯ"); shownHeader = true; }
            ImGui::PushID((int)m.id);
            if (row("search.msg", y, false, nullptr)) { openId = m.chat; openMsg = m.id; }
            float cy = y + rowH / 2, tx = r.Min.x + px(20);
            std::string when = listTime(m.time);
            float wt = textSize(when.c_str(), .76f).x;
            text(ImVec2(r.Max.x - px(20) - wt, cy - fs(.9f)), G.p.muted, when.c_str(), .76f);
            textClipped(ImVec2(tx, cy - fs(.95f) - px(1)), r.GetWidth() - px(50) - wt, G.p.text, chatTitle(*c).c_str(), .95f, true);
            textClipped(ImVec2(tx, cy + px(3)), r.GetWidth() - px(40), G.p.muted, set.privacy ? "••••••••" : m.text, .86f);
            ImGui::PopID();
            y += rowH;
            hits++;
            found++;
        }
        if (!found) {
            textCentered(ImVec2(r.GetCenter().x, view.Min.y + px(70)), G.p.muted, "Ничего не нашлось", .95f);
        }
        listScroll.content = y - top + px(20);
        if (openUser) openId = tv_open_direct(db, me, openUser);
        if (openId) {
            openChat(openId, openMsg);
            search[0] = 0;
            ImGui::ClearActiveID();
        }
    }
    listScroll.bar("side.scroll", view);

    if (!search[0]) {
        ImVec2 c(r.Max.x - px(44), r.Max.y - px(44));
        ImRect fab(c.x - px(27), c.y - px(27), c.x + px(27), c.y + px(27));
        bool hov, held;
        bool clicked = hit("side.new", fab, &hov, &held);
        float h = smooth(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
        float rad = px(26) * (1 + .08f * h - (held ? .06f : 0));
        shadow(ImRect(c.x - rad, c.y - rad, c.x + rad, c.y + rad), rad, 1.4f);
        d->AddCircleFilled(c, rad, col(G.p.accent), 48);
        icon(Icon::Edit, c, px(22), col(G.p.onAccent));
        tooltip("Новый чат");
        if (clicked) open(Overlay::NewChat);
    }
    ImGui::PopClipRect();
}

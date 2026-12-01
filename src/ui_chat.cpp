// Открытый чат: фон, шапка, сообщения, поле ввода и меню.
#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>

void App::drawBackground(const ImRect &r) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilledMultiColor(r.Min, r.Max, col(G.p.bg), col(G.p.bg), col(G.p.bg2), col(G.p.bg2));
    if (!set.wallpaper) return;
    d->PushClipRect(r.Min, r.Max, true);
    ImU32 ink = col(G.p.pattern, luminance(G.p.bg) > .5f ? .16f : .10f);
    float t = px(1.4f);
    if (set.wallpaper == 1) {
        float step = px(28);
        for (int j = 0; r.Min.y + j * step < r.Max.y; j++)
            for (float x = r.Min.x + (j % 2) * step / 2; x < r.Max.x; x += step)
                d->AddCircleFilled(ImVec2(x, r.Min.y + j * step + px(8)), px(1.7f), ink, 8);
    } else if (set.wallpaper == 2) {
        for (float y = r.Min.y + px(20); y < r.Max.y + px(20); y += px(42)) {
            for (float x = r.Min.x; x <= r.Max.x + px(10); x += px(10))
                d->PathLineTo(ImVec2(x, y + std::sin((x - r.Min.x) / px(34) + y / px(60)) * px(9)));
            d->PathStroke(ink, t);
        }
    } else if (set.wallpaper == 3) {
        // разбросанные фигурки; положение зависит только от номера клетки
        float step = px(66);
        for (int j = 0; r.Min.y + j * step < r.Max.y; j++)
            for (int i = 0; r.Min.x + i * step < r.Max.x; i++) {
                unsigned h = (unsigned)(i * 73856093) ^ (unsigned)(j * 19349663);
                h ^= h >> 13;
                ImVec2 c(r.Min.x + i * step + px(14 + h % 32), r.Min.y + j * step + px(14 + (h / 37) % 32));
                float s = px(6 + (h / 7) % 4);
                switch ((h / 101) % 6) {
                case 0: d->AddCircle(c, s, ink, 16, t); break;
                case 1: icon(Icon::Heart, c, s * 2, ink); break;
                case 2: d->AddLine(ImVec2(c.x - s, c.y), ImVec2(c.x + s, c.y), ink, t);
                        d->AddLine(ImVec2(c.x, c.y - s), ImVec2(c.x, c.y + s), ink, t); break;
                case 3: d->AddTriangle(ImVec2(c.x, c.y - s), ImVec2(c.x + s, c.y + s * .8f), ImVec2(c.x - s, c.y + s * .8f), ink, t); break;
                case 4: d->PathArcTo(c, s, IM_PI * .15f, IM_PI * 1.35f, 16); d->PathStroke(ink, t); break;
                default: d->AddCircleFilled(c, s * .35f, ink, 10); break;
                }
            }
    } else {
        for (float x = r.Min.x + px(34); x < r.Max.x; x += px(34)) d->AddLine(ImVec2(x, r.Min.y), ImVec2(x, r.Max.y), col(G.p.pattern, .07f), 1);
        for (float y = r.Min.y + px(34); y < r.Max.y; y += px(34)) d->AddLine(ImVec2(r.Min.x, y), ImVec2(r.Max.x, y), col(G.p.pattern, .07f), 1);
    }
    d->PopClipRect();
}

void App::drawChat(const ImRect &r) {
    const tv_chat *c = tv_find_chat(db, chat);
    if (!c) return;
    drawBackground(r);
    float searchH = std::floor(px(52) * smoothKey("chat.searchbar", 0, chatSearchOpen ? 1.0f : 0.0f, 16));
    float wantComposer = composerHeight(r.GetWidth());
    float compH = std::floor(smoothKey("chat.composer", 0, wantComposer, 22));

    ImRect head(r.Min, ImVec2(r.Max.x, r.Min.y + px(64)));
    ImRect body(ImVec2(r.Min.x, head.Max.y + searchH), ImVec2(r.Max.x, r.Max.y - compH));
    ImRect comp(ImVec2(r.Min.x, body.Max.y), r.Max);

    drawMessages(body, *c);
    c = tv_find_chat(db, chat);
    if (!c) return;

    if (searchH > 1) {
        ImRect bar(r.Min.x, head.Max.y, r.Max.x, head.Max.y + searchH);
        ImGui::PushClipRect(bar.Min, bar.Max, true);
        ImDrawList *d = ImGui::GetWindowDrawList();
        d->AddRectFilled(bar.Min, bar.Max, col(G.p.panel));
        d->AddRectFilled(ImVec2(bar.Min.x, bar.Max.y - 1), bar.Max, col(G.p.border));
        float by = bar.Max.y - px(26);
        Icon lens = Icon::Search;
        bool enter = field("chat.search", ImRect(r.Min.x + px(14), by - px(19), r.Max.x - px(190), by + px(19)), "Поиск в этом чате",
                           chatSearch, sizeof chatSearch, 0, focusChatSearch, &lens);
        if (focusChatSearch && searchH > px(20)) focusChatSearch = false;
        std::vector<int64_t> found;
        std::string q = utf8Lower(chatSearch);
        if (!q.empty())
            for (int i = db->msg_count - 1; i >= 0; i--)
                if (db->msgs[i].chat == chat && utf8Lower(db->msgs[i].text).find(q) != std::string::npos) found.push_back(db->msgs[i].id);
        int n = (int)found.size(), move = 0;
        if (q != lastChatQuery) { lastChatQuery = q; searchHit = 0; if (n) jumpTo = found[0]; }
        std::string label = q.empty() ? "" : n ? std::to_string(std::min(searchHit, n - 1) + 1) + " из " + std::to_string(n) : "нет";
        textCentered(ImVec2(r.Max.x - px(150), by), G.p.muted, label.c_str(), .85f);
        if (iconButton("chat.search.older", ImVec2(r.Max.x - px(102), by), px(16), Icon::Back, "Более раннее")) move = 1;
        if (iconButton("chat.search.newer", ImVec2(r.Max.x - px(66), by), px(16), Icon::Down, "Более позднее")) move = -1;
        if (enter) { move = 1; focusChatSearch = true; }
        if (move && n) { searchHit = (searchHit + move + n) % n; jumpTo = found[searchHit]; }
        if (iconButton("chat.search.close", ImVec2(r.Max.x - px(28), by), px(16), Icon::Close, "Закрыть")) {
            chatSearchOpen = false;
            chatSearch[0] = 0;
        }
        ImGui::PopClipRect();
    }
    drawChatHeader(head, *c);
    drawComposer(comp);
}

void App::drawChatHeader(const ImRect &r, const tv_chat &c) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(r.Min, r.Max, col(G.p.panel));
    d->AddRectFilled(ImVec2(r.Min.x, r.Max.y - 1), r.Max, col(G.p.border));
    float cy = r.GetCenter().y;
    chatAvatar(c, ImVec2(r.Min.x + px(34), cy), px(21));
    float tx = r.Min.x + px(66), maxW = r.GetWidth() - px(210);
    textClipped(ImVec2(tx, cy - fs(1.05f) - px(1)), maxW, G.p.text, chatTitle(c).c_str(), 1.05f, true);
    std::string sub = chatSubtitle(c);
    bool typing = sub == "печатает…";
    if (typing) {
        textClipped(ImVec2(tx, cy + px(3)), maxW, G.p.accent, "печатает", .83f);
        float x = tx + textSize("печатает", .83f).x + px(6);
        for (int i = 0; i < 3; i++) {
            float up = G.motion ? std::max(0.0f, (float)std::sin(ImGui::GetTime() * 7 - i * .9)) : 0;
            d->AddCircleFilled(ImVec2(x + i * px(7), cy + px(3) + fs(.83f) * .62f - up * px(4)), px(2.2f), col(G.p.accent), 10);
        }
        G.busy = true;
    } else textClipped(ImVec2(tx, cy + px(3)), maxW, G.p.muted, sub.c_str(), .83f);

    const tv_member *m = tv_find_member(&c, me);
    bool pinned = m && m->pinned;
    if (iconButton("head.search", ImVec2(r.Max.x - px(108), cy), px(19), Icon::Search, "Поиск (Ctrl+F)", chatSearchOpen)) {
        chatSearchOpen = !chatSearchOpen;
        focusChatSearch = chatSearchOpen;
        chatSearch[0] = 0;
    }
    if (iconButton("head.pin", ImVec2(r.Max.x - px(68), cy), px(19), Icon::Pin, pinned ? "Открепить чат" : "Закрепить чат", pinned))
        tv_set_pinned(db, c.id, me, !pinned);
    if (iconButton("head.more", ImVec2(r.Max.x - px(28), cy), px(19), Icon::More, "Ещё")) {
        menuChat = c.id;
        pendingPopup = "##chatmenu";
    }
}

// Прямоугольник с разным скруглением углов.
static void bubbleShape(const ImVec2 &a, const ImVec2 &b, ImU32 color, float tl, float tr, float br, float bl) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->PathArcTo(ImVec2(a.x + tl, a.y + tl), tl, IM_PI, IM_PI * 1.5f, 10);
    d->PathArcTo(ImVec2(b.x - tr, a.y + tr), tr, IM_PI * 1.5f, IM_PI * 2, 10);
    d->PathArcTo(ImVec2(b.x - br, b.y - br), br, 0, IM_PI * .5f, 10);
    d->PathArcTo(ImVec2(a.x + bl, b.y - bl), bl, IM_PI * .5f, IM_PI, 10);
    d->PathFillConvex(color);
}

static void hiddenText(ImVec2 at, ImVec2 size, float lineH, const ImVec4 &ink, float a) {
    int lines = std::max(1, (int)std::round(size.y / lineH));
    for (int i = 0; i < lines; i++) {
        float w = (i == lines - 1 && lines > 1) ? size.x * .6f : size.x;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x, at.y + i * lineH + lineH * .22f),
            ImVec2(at.x + w, at.y + i * lineH + lineH * .78f), col(ink, .28f * a), lineH * .28f);
    }
}

void App::drawMessages(const ImRect &view, const tv_chat &c) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    ImGuiIO &io = ImGui::GetIO();
    double now = ImGui::GetTime();

    struct Row {
        int index;
        float y, h;
        ImVec2 bubble, textBox;
        bool own, first, last, date, inlineMeta;
        std::string meta, author;
        float quoteH, authorH, metaW;
    };
    std::vector<int> ids;
    for (int i = 0; i < db->msg_count; i++) if (db->msgs[i].chat == c.id) ids.push_back(i);

    bool group = c.kind == TV_GROUP;
    float colW = std::min(view.GetWidth() - px(32), px(860));
    float colX = view.Min.x + (view.GetWidth() - colW) / 2;
    float avatarSpace = group ? px(44) : 0;
    float padX = px(set.compact ? 11.0f : 14.0f), padY = px(set.compact ? 5.0f : 9.0f);
    float maxText = std::max(px(120), std::min(colW * .76f, px(540)) - padX * 2);
    float lineH = fs(1);

    std::vector<Row> rows;
    float total = px(12);
    for (size_t k = 0; k < ids.size(); k++) {
        const tv_msg &m = db->msgs[ids[k]];
        const tv_msg *prev = k ? &db->msgs[ids[k - 1]] : nullptr;
        const tv_msg *next = k + 1 < ids.size() ? &db->msgs[ids[k + 1]] : nullptr;
        Row r{};
        r.index = ids[k];
        r.own = m.author == me;
        r.date = !prev || !sameDay(prev->time, m.time);
        r.first = r.date || prev->author != m.author || m.time - prev->time > 300;
        r.last = !next || next->author != m.author || next->time - m.time > 300 || !sameDay(next->time, m.time);
        if (r.date) total += px(40);
        total += r.first ? px(set.compact ? 7.0f : 11.0f) : px(3);

        r.meta = timeShort(m.time);
        if (m.edited) r.meta = "изменено " + r.meta;
        r.metaW = textSize(r.meta.c_str(), .72f).x + (r.own && c.kind != TV_BOT && c.kind != TV_SAVED ? px(20) : 0);
        r.textBox = textSize(m.text, 1, false, maxText);
        float w = r.textBox.x, h = r.textBox.y;
        if (group && !r.own && r.first) {
            r.author = userName(m.author);
            r.authorH = fs(.88f) + px(3);
            w = std::max(w, std::min(maxText, textSize(r.author.c_str(), .88f, true).x));
            h += r.authorH;
        }
        if (m.reply_to) {
            const tv_msg *q = tv_find_msg(db, m.reply_to);
            r.quoteH = fs(.82f) * 2 + px(14);
            float qw = q ? std::max(textSize(userName(q->author).c_str(), .82f, true).x,
                                    textSize(oneLine(std::string(q->text).substr(0, 200)).c_str(), .82f).x) : px(160);
            w = std::max(w, std::min(maxText, std::max(px(130), qw + px(14))));
            h += r.quoteH;
        }
        r.inlineMeta = !m.like_count && r.textBox.y < lineH * 1.5f && r.textBox.x + px(12) + r.metaW <= maxText;
        if (r.inlineMeta) w = std::max(w, r.textBox.x + px(12) + r.metaW);
        else if (m.like_count) { w = std::max(w, px(60) + r.metaW); h += px(30); }
        else { w = std::max(w, r.metaW); h += fs(.72f) + px(2); }
        r.bubble = ImVec2(std::ceil(w + padX * 2), std::ceil(h + padY * 2));
        r.y = total;
        r.h = r.bubble.y;
        total += r.h;
        rows.push_back(r);
    }
    total += px(14);

    // новые сообщения внизу
    int count = (int)ids.size();
    bool justOpened = lastMsgCount < 0;
    if (!justOpened && count > lastMsgCount && count) {
        if (db->msgs[ids.back()].author == me) msgScroll.stick = true;
        else if (!msgScroll.stick) newBelow += count - lastMsgCount;
    }
    lastMsgCount = count;

    msgScroll.content = total;
    float lift = total < view.GetHeight() ? view.GetHeight() - total : 0;
    if (jumpTo) {
        for (const Row &r : rows)
            if (db->msgs[r.index].id == jumpTo) {
                msgScroll.stick = false;
                msgScroll.target = std::clamp(r.y + r.h / 2 - view.GetHeight() / 2, 0.0f, msgScroll.maxFor(view));
                flashMsg = jumpTo;
                flashAt = now;
            }
        jumpTo = 0;
    }
    float scroll = msgScroll.update(view);
    if (justOpened && msgScroll.stick) scroll = msgScroll.pos = msgScroll.target = msgScroll.maxFor(view);

    float appear = easeOut(smoothKey("chat.fade", c.id * 1000 + (int64_t)(chatOpenedAt * 10), 1.0f, 9, 0.0f));
    float top = view.Min.y + lift - scroll + (1 - appear) * px(14);

    ImGui::PushClipRect(view.Min, view.Max, true);
    bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    float toBottom = msgScroll.maxFor(view) - msgScroll.pos;
    ImVec2 fabPos(view.Max.x - px(38), view.Max.y - px(34));
    bool overFab = toBottom > px(150) && std::hypot(io.MousePos.x - fabPos.x, io.MousePos.y - fabPos.y) < px(24);

    if (rows.empty()) {
        ImVec2 m = view.GetCenter();
        const char *s = c.kind == TV_SAVED ? "Сохраняй сюда заметки и идеи" : "Здесь пока тихо. Напиши первым!";
        ImVec2 z = textSize(s, .95f);
        d->AddRectFilled(ImVec2(m.x - z.x / 2 - px(18), m.y - px(20)), ImVec2(m.x + z.x / 2 + px(18), m.y + px(20)), col(G.p.panel, .92f), px(20));
        textCentered(m, G.p.muted, s, .95f);
    }

    int64_t likeMsg = 0, replyMsg = 0, jumpMsg = 0;
    for (const Row &r : rows) {
        const tv_msg &m = db->msgs[r.index];
        float y = top + r.y;
        if (r.date) {
            float dy = y - px(r.first ? (set.compact ? 7.0f : 11.0f) : 3.0f) - px(22);
            if (dy > view.Min.y - px(30) && dy < view.Max.y + px(30)) {
                std::string day = dayLabel(m.time);
                ImVec2 z = textSize(day.c_str(), .78f, true);
                ImVec2 mid(view.GetCenter().x, dy + px(2));
                d->AddRectFilled(ImVec2(mid.x - z.x / 2 - px(12), mid.y - px(12)), ImVec2(mid.x + z.x / 2 + px(12), mid.y + px(12)),
                                 col(G.p.panel, .9f * appear), px(12));
                textCentered(mid, G.p.muted, day.c_str(), .78f, true, appear);
            }
        }
        if (y > view.Max.y + px(20) || y + r.h < view.Min.y - px(20)) continue;

        float a = appear, slide = 0;
        if (m.id >= freshFrom) {
            auto it = born.emplace(m.id, now).first;
            float t = G.motion ? (float)((now - it->second) / .34) : 1.0f;
            if (t < 1) { G.busy = true; a *= easeOut(t); slide = (1 - easeOut(t)) * px(22); }
        }
        float bx = r.own ? colX + colW - r.bubble.x : colX + avatarSpace;
        ImVec2 p0(std::floor(bx), std::floor(y + slide)), p1(p0.x + r.bubble.x, p0.y + r.bubble.y);
        mark("msg:" + std::to_string((long long)m.id), ImRect(p0, p1));
        mark(std::string("text:") + m.text, ImRect(p0, p1));

        ImRect hoverArea(ImVec2(p0.x - (r.own ? px(44) : 0), p0.y), ImVec2(p1.x + (r.own ? 0 : px(44)), p1.y));
        bool near_ = windowHovered && !overFab && view.Contains(io.MousePos) && hoverArea.Contains(io.MousePos);
        bool over = near_ && ImRect(p0, p1).Contains(io.MousePos);

        if (m.id == flashMsg) {
            float f = 1 - (float)(now - flashAt) / 1.8f;
            if (f > 0) {
                d->AddRectFilled(ImVec2(view.Min.x, p0.y - px(4)), ImVec2(view.Max.x, p1.y + px(4)), col(G.p.accent, .2f * std::min(1.0f, f * 2)));
                G.busy = true;
            }
        }

        float rad = std::min(px(set.radius), r.bubble.y / 2), small = std::min(px(5), rad);
        ImVec4 fill = r.own ? G.p.bubbleOut : G.p.bubbleIn;
        ImVec4 ink = r.own ? G.p.textOut : G.p.text;
        ImVec4 faint = r.own ? G.p.mutedOut : G.p.muted;
        bubbleShape(ImVec2(p0.x, p0.y + px(1.5f)), ImVec2(p1.x, p1.y + px(1.5f)), col(ImVec4(0, 0, 0, 1), .07f * a),
                    rad, rad, r.own && r.last ? small : rad, !r.own && r.last ? small : rad);
        bubbleShape(p0, p1, col(fill, a), rad, rad, r.own && r.last ? small : rad, !r.own && r.last ? small : rad);
        if (group && !r.own && r.last) avatar(ImVec2(colX + px(17), p1.y - px(17)), px(17), userName(m.author).c_str(), m.author, a);

        float tx = p0.x + padX, ty = p0.y + padY;
        if (r.authorH > 0) {
            static const uint32_t names[] = {0xD9534F, 0xD97B29, 0x3F9960, 0x2C8CA3, 0x4A7FD6, 0x8066D6, 0xC84F8C, 0x9C7E57};
            textClipped(ImVec2(tx, ty), r.bubble.x - padX * 2, rgb(names[(uint64_t)m.author % 8]), r.author.c_str(), .88f, true, a);
            ty += r.authorH;
        }
        bool hide = set.privacy && !over;
        if (m.reply_to) {
            const tv_msg *q = tv_find_msg(db, m.reply_to);
            ImRect box(tx, ty, p1.x - padX, ty + r.quoteH - px(6));
            ImVec4 bar = r.own ? G.p.textOut : G.p.accent;
            d->AddRectFilled(box.Min, box.Max, col(bar, .13f * a), px(6));
            d->AddRectFilled(box.Min, ImVec2(box.Min.x + px(3), box.Max.y), col(bar, .9f * a), px(2));
            float qx = box.Min.x + px(10), qw = box.Max.x - qx - px(4);
            textClipped(ImVec2(qx, ty + px(3)), qw, bar, q ? userName(q->author).c_str() : "Ответ", .82f, true, a);
            textClipped(ImVec2(qx, ty + px(4) + fs(.82f)), qw, faint, !q ? "Сообщение удалено" : hide ? "••••••" : q->text, .82f, false, a);
            if (over && box.Contains(io.MousePos)) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (q && ImGui::IsMouseClicked(0)) jumpMsg = q->id;
            }
            ty += r.quoteH;
        }
        if (hide) hiddenText(ImVec2(tx, ty), r.textBox, lineH, ink, a);
        else text(ImVec2(tx, ty), ink, m.text, 1, false, maxText, a);

        float metaY = p1.y - padY - fs(.72f) + px(1), metaX = p1.x - padX - r.metaW;
        text(ImVec2(metaX, metaY), faint, r.meta.c_str(), .72f, false, 0, a);
        if (r.own && c.kind != TV_BOT && c.kind != TV_SAVED) {
            bool read = false;
            for (int i = 0; i < c.member_count; i++)
                if (c.members[i].user != me && c.members[i].last_read >= m.id) read = true;
            icon(read ? Icon::Checks : Icon::Check, ImVec2(p1.x - padX - px(7), metaY + fs(.72f) / 2 + px(1)), px(15), col(faint, a), px(1.4f));
        }
        if (m.like_count) {
            bool mine = false;
            for (int i = 0; i < m.like_count; i++) if (m.likes[i] == me) mine = true;
            std::string n = std::to_string(m.like_count);
            ImRect pill(tx, p1.y - padY - px(24), tx + px(34) + textSize(n.c_str(), .8f, true).x + px(4), p1.y - padY);
            ImVec4 base = r.own ? G.p.textOut : G.p.accent;
            d->AddRectFilled(pill.Min, pill.Max, col(base, (mine ? .28f : .13f) * a), px(12));
            float pop = 1;
            auto it = popped.find(m.id);
            if (it != popped.end() && G.motion) {
                float t = (float)((now - it->second) / .45);
                if (t < 1) { pop = 1 + std::sin(t * IM_PI) * .8f; G.busy = true; }
            }
            icon(Icon::Heart, ImVec2(pill.Min.x + px(15), pill.GetCenter().y), px(15) * pop, col(rgb(0xF0526C), a));
            text(ImVec2(pill.Min.x + px(27), pill.GetCenter().y - fs(.8f) / 2), ink, n.c_str(), .8f, true, 0, a);
            if (over && pill.Contains(io.MousePos)) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::IsMouseClicked(0)) likeMsg = m.id;
            }
        }

        ImGui::PushID((int)m.id);
        float quick = smooth(ImGui::GetID("quick"), near_ ? 1.0f : 0.0f, 18);
        if (quick > .05f) {
            ImVec2 q(r.own ? p0.x - px(22) : p1.x + px(22), (p0.y + p1.y) / 2);
            G.alpha = quick;
            d->AddCircleFilled(q, px(15), col(G.p.panel, .95f), 24);
            if (iconButton("msg.reply", q, px(15), Icon::Reply, "Ответить")) replyMsg = m.id;
            G.alpha = 1;
        }
        ImGui::PopID();

        if (over) {
            if (ImGui::IsMouseClicked(1)) { menuMsg = m.id; pendingPopup = "##msgmenu"; }
            else if (ImGui::IsMouseDoubleClicked(0)) likeMsg = m.id;
        }
    }

    // кнопка «вниз»
    float show = smoothKey("chat.down", 0, toBottom > px(150) ? 1.0f : 0.0f, 16);
    if (show > .03f) {
        G.alpha = show;
        float rad = px(21) * (.6f + .4f * show);
        shadow(ImRect(fabPos.x - rad, fabPos.y - rad, fabPos.x + rad, fabPos.y + rad), rad);
        d->AddCircleFilled(fabPos, rad, col(G.p.panel), 32);
        if (iconButton("chat.bottom", fabPos, rad, Icon::Down, "Вниз")) { msgScroll.stick = true; newBelow = 0; }
        if (newBelow > 0) {
            d->AddCircleFilled(ImVec2(fabPos.x, fabPos.y - rad), px(10), col(G.p.accent), 20);
            textCentered(ImVec2(fabPos.x, fabPos.y - rad), G.p.onAccent, std::to_string(std::min(newBelow, 99)).c_str(), .72f, true);
        }
        G.alpha = 1;
    }
    msgScroll.bar("chat.scroll", view);
    ImGui::PopClipRect();

    if (msgScroll.stick) {
        newBelow = 0;
        if (overlay == Overlay::None) tv_mark_read(db, c.id, me);
    }
    if (likeMsg) {
        tv_toggle_like(db, likeMsg, me);
        popped[likeMsg] = now;
    }
    if (replyMsg) startReply(replyMsg);
    if (jumpMsg) jumpTo = jumpMsg;
}

float App::composerHeight(float width) const {
    float wrap = std::max(px(80), std::min(width, px(892)) - px(16 + 74 + 36));
    std::string s = draft[0] ? draft : " ";
    if (s.back() == '\n') s += " ";
    float h = textSize(s.c_str(), 1, false, wrap).y;
    float lines = std::min(h, fs(1) * 6);
    return std::max(px(46), lines + px(24)) + px(20) + ((replyTo || editing) ? px(48) : 0);
}

void App::drawComposer(const ImRect &r) {
    ImDrawList *d = ImGui::GetWindowDrawList();
    ImGui::PushClipRect(r.Min, r.Max, true);
    d->AddRectFilled(r.Min, r.Max, col(G.p.panel));
    d->AddRectFilled(r.Min, ImVec2(r.Max.x, r.Min.y + 1), col(G.p.border));
    float w = std::min(r.GetWidth(), px(892));
    float x0 = r.Min.x + (r.GetWidth() - w) / 2;
    float y = r.Min.y + px(10);

    if (replyTo || editing) {
        const tv_msg *m = tv_find_msg(db, editing ? editing : replyTo);
        if (!m) cancelComposerMode();
        else {
            float cy = y + px(19);
            icon(editing ? Icon::Edit : Icon::Reply, ImVec2(x0 + px(36), cy), px(19), col(G.p.accent));
            d->AddRectFilled(ImVec2(x0 + px(60), y + px(3)), ImVec2(x0 + px(63), y + px(36)), col(G.p.accent), px(2));
            std::string head = editing ? "Редактирование" : "Ответ: " + userName(m->author);
            textClipped(ImVec2(x0 + px(74), y + px(3)), w - px(140), G.p.accent, head.c_str(), .85f, true);
            textClipped(ImVec2(x0 + px(74), y + px(5) + fs(.85f)), w - px(140), G.p.muted, set.privacy ? "••••••" : m->text, .85f);
            if (iconButton("comp.cancel", ImVec2(x0 + w - px(37), cy), px(16), Icon::Close, "Отменить (Esc)")) cancelComposerMode();
            y += px(48);
        }
    }

    float boxH = std::max(px(46), r.Max.y - y - px(10));
    ImRect box(x0 + px(16), y, x0 + w - px(74), y + boxH);
    d->AddRectFilled(box.Min, box.Max, col(G.p.field), px(23));
    mark("comp.input", box);

    float wrapW = box.GetWidth() - px(36);
    float textH = textSize(draft[0] ? draft : " ", 1, false, wrapW).y;
    if (draft[0] && draft[std::strlen(draft) - 1] == '\n') textH += fs(1);
    float padY = std::max(px(8), (boxH - textH) / 2);

    ImGui::PushID(composerGen);
    ImGui::SetCursorScreenPos(ImVec2(box.Min.x + px(18), box.Min.y + padY));
    ImGuiID id = ImGui::GetID("##message");
    bool wasActive = ImGui::GetActiveID() == id;
    if (focusComposer && overlay == Overlay::None && !ImGui::IsMouseDown(0)) {
        ImGui::SetKeyboardFocusHere();
        focusComposer = false;
    }
    std::string before = draft;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackAlways;
    if (set.enterSends) flags |= ImGuiInputTextFlags_CtrlEnterForNewLine;
    bool submit = ImGui::InputTextMultiline("##message", draft, sizeof draft,
                                            ImVec2(box.GetWidth() - px(24), std::max(fs(1), boxH - padY * 2) + px(1)), flags,
        [](ImGuiInputTextCallbackData *data) {
            // после подстановки черновика курсор — в конец, а не выделить всё
            bool *toEnd = (bool *)data->UserData;
            if (*toEnd) {
                data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
                *toEnd = false;
            }
            return 0;
        }, &caretToEnd);
    bool active = ImGui::IsItemActive();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::PopID();
    if (!draft[0]) text(ImVec2(box.Min.x + px(19), box.Min.y + padY), G.p.muted, editing ? "Новый текст…" : "Сообщение…");

    if (wasActive && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) setComposer(before.c_str());
    else if (active && !draft[0] && !editing && ImGui::IsKeyPressed(ImGuiKey_UpArrow, false)) {
        for (int i = db->msg_count - 1; i >= 0; i--)
            if (db->msgs[i].chat == chat && db->msgs[i].author == me) { startEdit(db->msgs[i].id); break; }
    }

    bool ready = std::string(draft).find_first_not_of(" \t\r\n") != std::string::npos;
    ImVec2 sc(x0 + w - px(40), r.Max.y - px(33));
    bool hov, held;
    bool clicked = hit("comp.send", ImRect(sc.x - px(23), sc.y - px(23), sc.x + px(23), sc.y + px(23)), &hov, &held);
    float on = smooth(ImGui::GetItemID(), ready ? 1.0f : 0.0f, 16);
    float hv = smooth(ImGui::GetItemID() + 1, hov && ready ? 1.0f : 0.0f);
    float rad = px(21) * (.9f + .1f * on + .06f * hv - (held ? .08f : 0));
    d->AddCircleFilled(sc, rad, col(mix(G.p.field, G.p.accent, on)), 40);
    icon(editing ? Icon::Check : Icon::Send, ImVec2(sc.x + px(editing ? 0.0f : 1.0f), sc.y), px(21), col(mix(G.p.muted, G.p.onAccent, on)),
         editing ? px(2.4f) : 0);
    tooltip(set.enterSends ? "Enter — отправить, Shift+Enter — новая строка" : "Ctrl+Enter — отправить");
    ImGui::PopClipRect();

    if (submit || clicked) {
        if (ready) send();
        focusComposer = true;
    }
}

static bool menuItem(const char *id, Icon i, const char *label, bool danger = false) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = std::max(px(220), textSize(label, .93f).x + px(60)), h = px(36);
    mark(id, ImRect(p, ImVec2(p.x + w, p.y + h)));
    bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
    if (ImGui::IsItemHovered()) {
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(G.p.hover), px(8));
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImVec4 c = danger ? G.p.danger : G.p.text;
    icon(i, ImVec2(p.x + px(20), p.y + h / 2), px(17), col(danger ? c : G.p.muted));
    text(ImVec2(p.x + px(42), p.y + h / 2 - fs(.93f) / 2), c, label, .93f);
    if (clicked) ImGui::CloseCurrentPopup();
    return clicked;
}

void App::contextMenus() {
    if (pendingPopup) {
        ImGui::OpenPopup(pendingPopup);
        pendingPopup = nullptr;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(6), px(6)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, px(1)));
    if (ImGui::BeginPopup("##msgmenu")) {
        const tv_msg *m = tv_find_msg(db, menuMsg);
        const tv_chat *c = m ? tv_find_chat(db, m->chat) : nullptr;
        if (!m || !c || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        else {
            int64_t id = m->id;
            bool own = m->author == me;
            if (menuItem("menu.reply", Icon::Reply, "Ответить")) startReply(id);
            if (menuItem("menu.like", Icon::Heart, "Сердечко")) { tv_toggle_like(db, id, me); popped[id] = ImGui::GetTime(); }
            if (menuItem("menu.copy", Icon::Copy, "Копировать текст")) { ImGui::SetClipboardText(m->text); toast("Скопировано"); }
            if (c->kind != TV_SAVED && menuItem("menu.save", Icon::Bookmark, "В избранное")) {
                int64_t saved = tv_open_direct(db, me, me);
                std::string copy = m->text;
                if (saved && tv_send(db, saved, me, copy.c_str(), 0, (int64_t)std::time(nullptr))) toast("Сохранено в избранное");
            }
            if (own && menuItem("menu.edit", Icon::Edit, "Изменить")) startEdit(id);
            if ((own || c->kind != TV_GROUP) && menuItem("menu.delete", Icon::Trash, "Удалить", true))
                confirm("Удалить сообщение?", "Оно пропадёт у всех участников чата.", "Удалить", [this, id] {
                    if (editing == id) cancelComposerMode();
                    if (replyTo == id) replyTo = 0;
                    tv_delete(db, id, me);
                });
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##chatmenu")) {
        const tv_chat *c = tv_find_chat(db, menuChat);
        const tv_member *m = tv_find_member(c, me);
        if (!m || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        else {
            int64_t id = c->id;
            bool pinned = m->pinned;
            if (menuItem("menu.pin", Icon::Pin, pinned ? "Открепить" : "Закрепить")) tv_set_pinned(db, id, me, !pinned);
            if (tv_unread(db, id, me) && menuItem("menu.read", Icon::Checks, "Прочитано")) tv_mark_read(db, id, me);
            if (menuItem("menu.export", Icon::Folder, "Сохранить в файл .txt")) exportChat(id);
            if (c->kind == TV_GROUP) {
                if (menuItem("menu.leave", Icon::Logout, "Выйти из группы", true))
                    confirm("Выйти из группы?", "Вернуться без нового приглашения не получится.", "Выйти", [this, id] {
                        if (chat == id) chat = 0;
                        tv_leave_group(db, id, me);
                    });
            } else if (menuItem("menu.clear", Icon::Trash, "Очистить переписку", true))
                confirm("Очистить переписку?", "Все сообщения этого чата удалятся навсегда, у всех участников.", "Очистить", [this, id] {
                    if (chat == id) { replyTo = 0; if (editing) cancelComposerMode(); }
                    tv_clear_chat(db, id, me);
                });
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

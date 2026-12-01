#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void hex(const uint8_t *p, char out[65]) {
    int i;
    for (i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", p[i]);
}

int main(void) {
    uint8_t h[32], salt[16] = {1, 2, 3}, *blob, *bad;
    char s[65], longpass[101];
    size_t size, cut;
    tv_db *db, *copy;
    int64_t a, b, c, direct, saved, group, m, reply, others[3];

    tv_sha256("abc", 3, h); hex(h, s);
    CHECK(!strcmp(s, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    tv_pbkdf2("password", (const uint8_t *)"salt", 4, 1, h); hex(h, s);
    CHECK(!strcmp(s, "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b"));
    tv_pbkdf2("password", (const uint8_t *)"salt", 4, 4096, h); hex(h, s);
    CHECK(!strcmp(s, "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a"));
    memset(longpass, 'x', 100); longpass[100] = 0;
    tv_pbkdf2(longpass, salt, 16, 2, h);

    db = tv_new();
    CHECK(tv_register(db, "no-at", "A", "secret1", salt, 1) == TV_BAD_EMAIL);
    CHECK(tv_register(db, "a@b", "A", "secret1", salt, 1) == TV_BAD_EMAIL);
    CHECK(tv_register(db, "a@@b.c", "A", "secret1", salt, 1) == TV_BAD_EMAIL);
    CHECK(tv_register(db, "a@b.co", "  ", "secret1", salt, 1) == TV_BAD_NAME);
    CHECK(tv_register(db, "a@b.co", "A", "123", salt, 1) == TV_BAD_PASSWORD);
    a = tv_register(db, " Anna@Mail.com ", "Аня", "secret1", salt, 1);
    CHECK(a > 0);
    CHECK(tv_register(db, "anna@mail.com", "X", "secret1", salt, 1) == TV_EMAIL_TAKEN);
    b = tv_register(db, "bob@mail.com", "Боб", "secret2", salt, 1);
    c = tv_register(db, "kate@mail.com", "Катя", "secret3", salt, 1);
    CHECK(tv_login(db, "ANNA@mail.com", "secret1") == a);
    CHECK(tv_login(db, "anna@mail.com", "secret2") == 0);
    CHECK(tv_login(db, "nobody@mail.com", "secret1") == 0);
    CHECK(db->chat_count == 6 && db->msg_count == 3);

    direct = tv_open_direct(db, a, b);
    CHECK(direct && tv_open_direct(db, b, a) == direct);
    saved = tv_open_direct(db, a, a);
    CHECK(tv_find_chat(db, saved)->kind == TV_SAVED && db->chat_count == 7);
    others[0] = b; others[1] = b; others[2] = c;
    group = tv_create_group(db, "Друзья", a, others, 3);
    CHECK(tv_find_chat(db, group)->member_count == 3);
    CHECK(!tv_create_group(db, " ", a, others, 3));

    CHECK(!tv_send(db, direct, c, "чужой", 0, 2));
    CHECK(!tv_send(db, direct, a, " \n ", 0, 2));
    CHECK(!tv_send(db, direct, TV_BOT_ID, "bot", 0, 2));
    m = tv_send(db, direct, a, "  Привет  ", 0, 2);
    CHECK(m && !strcmp(tv_find_msg(db, m)->text, "Привет"));
    CHECK(tv_unread(db, direct, b) == 1 && tv_unread(db, direct, a) == 0);
    tv_mark_read(db, direct, b);
    CHECK(tv_unread(db, direct, b) == 0);
    reply = tv_send(db, direct, b, "И тебе", m, 3);
    CHECK(tv_find_msg(db, reply)->reply_to == m);
    CHECK(!tv_edit(db, m, b, "взлом"));
    CHECK(tv_edit(db, m, a, "Привет!") && tv_find_msg(db, m)->edited);
    CHECK(tv_toggle_like(db, m, b) && tv_find_msg(db, m)->like_count == 1);
    CHECK(!tv_toggle_like(db, m, c));
    CHECK(tv_toggle_like(db, m, b) && tv_find_msg(db, m)->like_count == 0);
    tv_toggle_like(db, m, a);
    tv_set_pinned(db, direct, a, 1);
    tv_set_draft(db, direct, a, "черновик");
    tv_set_prefs(db, a, "theme=1\n");
    tv_set_prefs(db, 0, "last=1\n");

    blob = tv_serialize(db, &size);
    CHECK(blob);
    copy = tv_deserialize(blob, size);
    CHECK(copy && copy->msg_count == db->msg_count && copy->next_id == db->next_id);
    CHECK(tv_login(copy, "anna@mail.com", "secret1") == a);
    CHECK(!strcmp(tv_find_member(tv_find_chat(copy, direct), a)->draft, "черновик"));
    CHECK(!strcmp(tv_find_user(copy, a)->prefs, "theme=1\n") && !strcmp(copy->prefs, "last=1\n"));
    CHECK(tv_find_msg(copy, m)->like_count == 1);
    tv_free(copy);

    /* повреждённые файлы отвергаются, а не роняют программу */
    for (cut = 0; cut < size; cut += 7) CHECK(!tv_deserialize(blob, cut));
    bad = malloc(size);
    for (cut = 0; cut + 32 < size; cut += 3) {
        memcpy(bad, blob, size);
        bad[cut] ^= 0xff;
        CHECK(!tv_deserialize(bad, size));
        tv_sha256(bad, size - 32, bad + size - 32);   /* даже с верной суммой не должно падать */
        tv_free(tv_deserialize(bad, size));
    }
    free(bad);
    free(blob);

    CHECK(tv_delete(db, m, b));          /* в личном чате можно удалить любое */
    CHECK(!tv_find_msg(db, m) && tv_find_msg(db, reply));
    m = tv_send(db, group, a, "в группе", 0, 4);
    CHECK(!tv_delete(db, m, b) && tv_delete(db, m, a));
    CHECK(tv_set_name(db, a, "  ") == TV_BAD_NAME);
    CHECK(tv_set_name(db, a, "Анна") == TV_OK && !strcmp(tv_find_user(db, a)->name, "Анна"));
    CHECK(tv_set_password(db, a, "wrong!!", "newpass1", salt) == TV_BAD_PASSWORD);
    CHECK(tv_set_password(db, a, "secret1", "newpass1", salt) == TV_OK);
    CHECK(tv_login(db, "anna@mail.com", "newpass1") == a && !tv_login(db, "anna@mail.com", "secret1"));
    CHECK(!tv_clear_chat(db, group, a));
    CHECK(!tv_clear_chat(db, direct, c) && tv_clear_chat(db, direct, a) && !tv_last_msg(db, direct));
    tv_send(db, group, b, "ещё", 0, 5);
    CHECK(tv_leave_group(db, group, a) && !tv_find_member(tv_find_chat(db, group), a));
    CHECK(tv_leave_group(db, group, b) && tv_leave_group(db, group, c));
    CHECK(!tv_find_chat(db, group) && !tv_last_msg(db, group));
    blob = tv_serialize(db, &size);
    copy = tv_deserialize(blob, size);
    CHECK(copy);
    tv_free(copy);
    free(blob);
    tv_free(db);
    puts("core: all tests passed");
    return 0;
}

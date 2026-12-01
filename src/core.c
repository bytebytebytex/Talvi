#include "core.h"
#include <stdlib.h>
#include <string.h>

#define PBKDF2_ROUNDS 120000u

/* ---------- SHA-256 и PBKDF2 (FIPS 180-4, RFC 8018) ---------- */
typedef struct { uint32_t h[8]; uint64_t bytes; uint8_t buf[64]; size_t used; } sha_ctx;

static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha_block(sha_ctx *c, const uint8_t *p) {
    static const uint32_t k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    uint32_t w[64], v[8];
    int i;
    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4*i] << 24 | (uint32_t)p[4*i+1] << 16 | (uint32_t)p[4*i+2] << 8 | p[4*i+3];
    for (; i < 64; i++) {
        uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
        uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    memcpy(v, c->h, sizeof v);
    for (i = 0; i < 64; i++) {
        uint32_t S1 = rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25);
        uint32_t ch = (v[4] & v[5]) ^ (~v[4] & v[6]);
        uint32_t t1 = v[7] + S1 + ch + k[i] + w[i];
        uint32_t S0 = rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22);
        uint32_t maj = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
        memmove(v + 1, v, 7 * sizeof v[0]);
        v[4] += t1;
        v[0] = t1 + S0 + maj;
    }
    for (i = 0; i < 8; i++) c->h[i] += v[i];
}

static void sha_init(sha_ctx *c) {
    static const uint32_t iv[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                                   0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(c->h, iv, sizeof iv);
    c->bytes = 0;
    c->used = 0;
}

static void sha_update(sha_ctx *c, const void *data, size_t n) {
    const uint8_t *p = data;
    c->bytes += n;
    while (n) {
        size_t take = 64 - c->used < n ? 64 - c->used : n;
        memcpy(c->buf + c->used, p, take);
        c->used += take; p += take; n -= take;
        if (c->used == 64) { sha_block(c, c->buf); c->used = 0; }
    }
}

static void sha_final(sha_ctx *c, uint8_t out[32]) {
    uint64_t bits = c->bytes * 8;
    uint8_t pad = 0x80, len[8];
    int i;
    sha_update(c, &pad, 1);
    pad = 0;
    while (c->used != 56) sha_update(c, &pad, 1);
    for (i = 0; i < 8; i++) len[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha_update(c, len, 8);
    for (i = 0; i < 32; i++) out[i] = (uint8_t)(c->h[i/4] >> (24 - 8 * (i % 4)));
}

void tv_sha256(const void *data, size_t size, uint8_t out[32]) {
    sha_ctx c;
    sha_init(&c);
    sha_update(&c, data, size);
    sha_final(&c, out);
}

void tv_pbkdf2(const char *password, const uint8_t *salt, size_t salt_size, uint32_t rounds, uint8_t out[32]) {
    uint8_t key[64] = {0}, pad[64], u[32];
    const uint8_t block[4] = {0, 0, 0, 1};
    size_t n = strlen(password);
    sha_ctx inner, outer, c;
    uint32_t r;
    int i;
    if (n > 64) tv_sha256(password, n, key); else memcpy(key, password, n);
    for (i = 0; i < 64; i++) pad[i] = key[i] ^ 0x36;
    sha_init(&inner); sha_update(&inner, pad, 64);
    for (i = 0; i < 64; i++) pad[i] = key[i] ^ 0x5c;
    sha_init(&outer); sha_update(&outer, pad, 64);

    c = inner; sha_update(&c, salt, salt_size); sha_update(&c, block, 4); sha_final(&c, u);
    c = outer; sha_update(&c, u, 32); sha_final(&c, u);
    memcpy(out, u, 32);
    for (r = 1; r < rounds; r++) {
        c = inner; sha_update(&c, u, 32); sha_final(&c, u);
        c = outer; sha_update(&c, u, 32); sha_final(&c, u);
        for (i = 0; i < 32; i++) out[i] ^= u[i];
    }
}

/* ---------- вспомогательное ---------- */
static char *copy_text(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

/* Гарантирует место ещё под один элемент. */
static int grow(void **items, int count, int *cap, size_t item) {
    void *p;
    int next;
    if (count < *cap) return 1;
    next = *cap ? *cap * 2 : 8;
    p = realloc(*items, (size_t)next * item);
    if (!p) return 0;
    *items = p;
    *cap = next;
    return 1;
}

static int is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* Копия без пробелов по краям; NULL, если пусто или длиннее max. */
static char *trimmed(const char *s, size_t max) {
    size_t n;
    char *d;
    while (is_space(*s)) s++;
    n = strlen(s);
    while (n && is_space(s[n-1])) n--;
    if (!n || n > max) return NULL;
    d = malloc(n + 1);
    if (d) { memcpy(d, s, n); d[n] = 0; }
    return d;
}

static int normalize_email(const char *in, char out[TV_NAME_MAX]) {
    char *t = trimmed(in, TV_NAME_MAX - 1), *at, *p;
    int ok = 0;
    if (!t) return 0;
    for (p = t; *p; p++) {
        if (is_space(*p)) goto done;
        if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
    }
    at = strchr(t, '@');
    if (at && at != t && !strchr(at + 1, '@')) {
        char *dot = strrchr(at + 1, '.');
        ok = dot && dot != at + 1 && dot[1];
    }
    if (ok) strcpy(out, t);
done:
    free(t);
    return ok;
}

/* ---------- база ---------- */
tv_db *tv_new(void) {
    tv_db *db = calloc(1, sizeof *db);
    if (!db) return NULL;
    db->next_id = 1;
    db->prefs = copy_text("");
    if (!db->prefs) { free(db); return NULL; }
    return db;
}

void tv_free(tv_db *db) {
    int i, j;
    if (!db) return;
    for (i = 0; i < db->user_count; i++) free(db->users[i].prefs);
    for (i = 0; i < db->chat_count; i++) {
        for (j = 0; j < db->chats[i].member_count; j++) free(db->chats[i].members[j].draft);
        free(db->chats[i].members);
    }
    for (i = 0; i < db->msg_count; i++) { free(db->msgs[i].text); free(db->msgs[i].likes); }
    free(db->users); free(db->chats); free(db->msgs); free(db->prefs); free(db);
}

tv_user *tv_find_user(const tv_db *db, int64_t id) {
    int i;
    for (i = 0; i < db->user_count; i++) if (db->users[i].id == id) return &db->users[i];
    return NULL;
}

tv_user *tv_find_email(const tv_db *db, const char *email) {
    char e[TV_NAME_MAX];
    int i;
    if (!normalize_email(email, e)) return NULL;
    for (i = 0; i < db->user_count; i++) if (!strcmp(db->users[i].email, e)) return &db->users[i];
    return NULL;
}

tv_chat *tv_find_chat(const tv_db *db, int64_t id) {
    int i;
    for (i = 0; i < db->chat_count; i++) if (db->chats[i].id == id) return &db->chats[i];
    return NULL;
}

tv_msg *tv_find_msg(const tv_db *db, int64_t id) {
    int lo = 0, hi = db->msg_count - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (db->msgs[mid].id == id) return &db->msgs[mid];
        if (db->msgs[mid].id < id) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

tv_member *tv_find_member(const tv_chat *chat, int64_t user) {
    int i;
    if (!chat) return NULL;
    for (i = 0; i < chat->member_count; i++) if (chat->members[i].user == user) return &chat->members[i];
    return NULL;
}

static tv_chat *add_chat(tv_db *db, int kind, const char *title, const int64_t *users, int n) {
    tv_chat c;
    int i;
    memset(&c, 0, sizeof c);
    if (!grow((void **)&db->chats, db->chat_count, &db->chat_cap, sizeof c)) return NULL;
    c.members = calloc((size_t)n, sizeof *c.members);
    if (!c.members) return NULL;
    for (i = 0; i < n; i++) {
        c.members[i].user = users[i];
        c.members[i].draft = copy_text("");
        if (!c.members[i].draft) {
            while (i--) free(c.members[i].draft);
            free(c.members);
            return NULL;
        }
    }
    c.member_count = n;
    c.id = db->next_id++;
    c.kind = kind;
    strncpy(c.title, title, TV_NAME_MAX - 1);
    db->chats[db->chat_count] = c;
    db->revision++;
    return &db->chats[db->chat_count++];
}

int64_t tv_register(tv_db *db, const char *email, const char *name, const char *password,
                    const uint8_t salt[16], int64_t now) {
    tv_user u;
    char *clean;
    tv_chat *bot;
    int64_t bot_id;
    memset(&u, 0, sizeof u);
    if (!normalize_email(email, u.email)) return TV_BAD_EMAIL;
    if (tv_find_email(db, u.email)) return TV_EMAIL_TAKEN;
    clean = trimmed(name, TV_NAME_MAX - 1);
    if (!clean) return TV_BAD_NAME;
    strcpy(u.name, clean);
    free(clean);
    if (strlen(password) < 6) return TV_BAD_PASSWORD;
    memcpy(u.salt, salt, 16);
    tv_pbkdf2(password, u.salt, 16, PBKDF2_ROUNDS, u.hash);
    u.prefs = copy_text("");
    if (!u.prefs || !grow((void **)&db->users, db->user_count, &db->user_cap, sizeof u)) {
        free(u.prefs);
        return TV_NO_MEMORY;
    }
    u.id = db->next_id++;
    db->users[db->user_count++] = u;
    db->revision++;
    add_chat(db, TV_SAVED, "Избранное", &u.id, 1);
    bot = add_chat(db, TV_BOT, "Помощник", &u.id, 1);
    if (bot) {
        bot_id = bot->id;
        tv_send(db, bot_id, TV_BOT_ID,
                "Привет! Я помощник и живу прямо в этой программе. Напиши «помощь», и я покажу, что умею.",
                0, now);
    }
    return u.id;
}

int tv_check_password(const tv_db *db, int64_t user, const char *password) {
    const tv_user *u = tv_find_user(db, user);
    uint8_t h[32], diff = 0;
    int i;
    if (!u) return 0;
    tv_pbkdf2(password, u->salt, 16, PBKDF2_ROUNDS, h);
    for (i = 0; i < 32; i++) diff |= h[i] ^ u->hash[i];
    return diff == 0;
}

int tv_set_name(tv_db *db, int64_t user, const char *name) {
    tv_user *u = tv_find_user(db, user);
    char *clean = trimmed(name, TV_NAME_MAX - 1);
    if (!u || !clean) { free(clean); return TV_BAD_NAME; }
    if (strcmp(u->name, clean)) { strcpy(u->name, clean); db->revision++; }
    free(clean);
    return TV_OK;
}

int tv_set_password(tv_db *db, int64_t user, const char *old_password, const char *new_password,
                    const uint8_t salt[16]) {
    tv_user *u = tv_find_user(db, user);
    if (!u || !tv_check_password(db, user, old_password) || strlen(new_password) < 6) return TV_BAD_PASSWORD;
    memcpy(u->salt, salt, 16);
    tv_pbkdf2(new_password, u->salt, 16, PBKDF2_ROUNDS, u->hash);
    db->revision++;
    return TV_OK;
}

int64_t tv_login(const tv_db *db, const char *email, const char *password) {
    const tv_user *u = tv_find_email(db, email);
    return u && tv_check_password(db, u->id, password) ? u->id : 0;
}

int64_t tv_open_direct(tv_db *db, int64_t me, int64_t other) {
    int64_t pair[2];
    tv_chat *c;
    int i;
    if (!tv_find_user(db, me) || !tv_find_user(db, other)) return 0;
    for (i = 0; i < db->chat_count; i++) {
        c = &db->chats[i];
        if (me == other ? c->kind == TV_SAVED && tv_find_member(c, me)
                        : c->kind == TV_DIRECT && tv_find_member(c, me) && tv_find_member(c, other))
            return c->id;
    }
    pair[0] = me; pair[1] = other;
    c = add_chat(db, me == other ? TV_SAVED : TV_DIRECT, me == other ? "Избранное" : "", pair, me == other ? 1 : 2);
    return c ? c->id : 0;
}

int64_t tv_create_group(tv_db *db, const char *title, int64_t owner, const int64_t *others, int n) {
    int64_t *all, result = 0;
    char *clean;
    int count = 1, i, j;
    if (!tv_find_user(db, owner) || n < 1) return 0;
    clean = trimmed(title, TV_NAME_MAX - 1);
    all = malloc((size_t)(n + 1) * sizeof *all);
    if (clean && all) {
        all[0] = owner;
        for (i = 0; i < n; i++) {
            for (j = 0; j < count && all[j] != others[i]; j++) {}
            if (j == count && tv_find_user(db, others[i])) all[count++] = others[i];
        }
        if (count > 1) {
            tv_chat *c = add_chat(db, TV_GROUP, clean, all, count);
            if (c) result = c->id;
        }
    }
    free(clean);
    free(all);
    return result;
}

int64_t tv_send(tv_db *db, int64_t chat, int64_t author, const char *text, int64_t reply_to, int64_t now) {
    const tv_chat *c = tv_find_chat(db, chat);
    const tv_msg *replied = reply_to ? tv_find_msg(db, reply_to) : NULL;
    tv_msg m;
    if (!c || !(tv_find_member(c, author) || (author == TV_BOT_ID && c->kind == TV_BOT))) return 0;
    memset(&m, 0, sizeof m);
    m.reply_to = replied && replied->chat == chat ? reply_to : 0;
    m.text = trimmed(text, TV_TEXT_MAX);
    if (!m.text || !grow((void **)&db->msgs, db->msg_count, &db->msg_cap, sizeof m)) {
        free(m.text);
        return 0;
    }
    m.id = db->next_id++;
    m.chat = chat;
    m.author = author;
    m.time = now;
    db->msgs[db->msg_count++] = m;
    db->revision++;
    if (author != TV_BOT_ID) tv_mark_read(db, chat, author);
    return m.id;
}

int tv_edit(tv_db *db, int64_t msg, int64_t user, const char *text) {
    tv_msg *m = tv_find_msg(db, msg);
    char *t;
    if (!m || m->author != user || !tv_find_member(tv_find_chat(db, m->chat), user)) return 0;
    t = trimmed(text, TV_TEXT_MAX);
    if (!t) return 0;
    if (strcmp(t, m->text)) {
        free(m->text);
        m->text = t;
        m->edited = 1;
        db->revision++;
    } else free(t);
    return 1;
}

int tv_delete(tv_db *db, int64_t msg, int64_t user) {
    tv_msg *m = tv_find_msg(db, msg);
    const tv_chat *c;
    int index;
    if (!m) return 0;
    c = tv_find_chat(db, m->chat);
    if (!tv_find_member(c, user) || (m->author != user && c->kind == TV_GROUP)) return 0;
    index = (int)(m - db->msgs);
    free(m->text);
    free(m->likes);
    memmove(m, m + 1, (size_t)(db->msg_count - index - 1) * sizeof *m);
    db->msg_count--;
    db->revision++;
    return 1;
}

int tv_toggle_like(tv_db *db, int64_t msg, int64_t user) {
    tv_msg *m = tv_find_msg(db, msg);
    int64_t *p;
    int i;
    if (!m || !tv_find_member(tv_find_chat(db, m->chat), user)) return 0;
    for (i = 0; i < m->like_count; i++) {
        if (m->likes[i] == user) {
            m->likes[i] = m->likes[--m->like_count];
            db->revision++;
            return 1;
        }
    }
    p = realloc(m->likes, (size_t)(m->like_count + 1) * sizeof *p);
    if (!p) return 0;
    m->likes = p;
    m->likes[m->like_count++] = user;
    db->revision++;
    return 1;
}

static void drop_messages(tv_db *db, int64_t chat) {
    int i, kept = 0;
    for (i = 0; i < db->msg_count; i++) {
        if (db->msgs[i].chat == chat) { free(db->msgs[i].text); free(db->msgs[i].likes); }
        else db->msgs[kept++] = db->msgs[i];
    }
    db->msg_count = kept;
}

int tv_clear_chat(tv_db *db, int64_t chat, int64_t user) {
    const tv_chat *c = tv_find_chat(db, chat);
    if (!tv_find_member(c, user) || c->kind == TV_GROUP) return 0;
    drop_messages(db, chat);
    db->revision++;
    return 1;
}

int tv_leave_group(tv_db *db, int64_t chat, int64_t user) {
    tv_chat *c = tv_find_chat(db, chat);
    tv_member *m = tv_find_member(c, user);
    if (!m || c->kind != TV_GROUP) return 0;
    free(m->draft);
    memmove(m, m + 1, (size_t)(c->member_count - (m - c->members) - 1) * sizeof *m);
    c->member_count--;
    if (!c->member_count) {
        int index = (int)(c - db->chats);
        drop_messages(db, chat);
        free(c->members);
        memmove(c, c + 1, (size_t)(db->chat_count - index - 1) * sizeof *c);
        db->chat_count--;
    }
    db->revision++;
    return 1;
}

const tv_msg *tv_last_msg(const tv_db *db, int64_t chat) {
    int i;
    for (i = db->msg_count - 1; i >= 0; i--) if (db->msgs[i].chat == chat) return &db->msgs[i];
    return NULL;
}

int tv_unread(const tv_db *db, int64_t chat, int64_t user) {
    const tv_member *me = tv_find_member(tv_find_chat(db, chat), user);
    int i, n = 0;
    if (!me) return 0;
    for (i = db->msg_count - 1; i >= 0 && db->msgs[i].id > me->last_read; i--)
        if (db->msgs[i].chat == chat && db->msgs[i].author != user) n++;
    return n;
}

void tv_mark_read(tv_db *db, int64_t chat, int64_t user) {
    tv_member *me = tv_find_member(tv_find_chat(db, chat), user);
    const tv_msg *last = tv_last_msg(db, chat);
    if (me && last && me->last_read < last->id) { me->last_read = last->id; db->revision++; }
}

void tv_set_pinned(tv_db *db, int64_t chat, int64_t user, int pinned) {
    tv_member *me = tv_find_member(tv_find_chat(db, chat), user);
    if (me && me->pinned != !!pinned) { me->pinned = !!pinned; db->revision++; }
}

static void replace_text(tv_db *db, char **slot, const char *value) {
    char *t;
    if (!strcmp(*slot, value)) return;
    t = copy_text(value);
    if (t) { free(*slot); *slot = t; db->revision++; }
}

void tv_set_draft(tv_db *db, int64_t chat, int64_t user, const char *draft) {
    tv_member *me = tv_find_member(tv_find_chat(db, chat), user);
    if (me) replace_text(db, &me->draft, draft);
}

void tv_set_prefs(tv_db *db, int64_t user, const char *prefs) {
    tv_user *u = tv_find_user(db, user);
    if (!user) replace_text(db, &db->prefs, prefs);
    else if (u) replace_text(db, &u->prefs, prefs);
}

/* ---------- файл: "TALV1", данные (little-endian), SHA-256 всего предыдущего ---------- */
typedef struct { uint8_t *data; size_t size, cap; int failed; } writer;

static void put(writer *w, const void *p, size_t n) {
    if (w->failed) return;
    if (w->size + n > w->cap) {
        size_t cap = (w->size + n) * 2 + 256;
        uint8_t *d = realloc(w->data, cap);
        if (!d) { w->failed = 1; return; }
        w->data = d; w->cap = cap;
    }
    memcpy(w->data + w->size, p, n);
    w->size += n;
}
static void put_int(writer *w, int64_t v) {
    uint8_t b[8];
    int i;
    for (i = 0; i < 8; i++) b[i] = (uint8_t)((uint64_t)v >> (8 * i));
    put(w, b, 8);
}
static void put_str(writer *w, const char *s) {
    size_t n = strlen(s);
    put_int(w, (int64_t)n);
    put(w, s, n);
}

uint8_t *tv_serialize(const tv_db *db, size_t *size) {
    writer w = {0, 0, 0, 0};
    uint8_t sum[32];
    int i, j;
    put(&w, "TALV1", 5);
    put_int(&w, db->next_id);
    put_str(&w, db->prefs);
    put_int(&w, db->user_count);
    for (i = 0; i < db->user_count; i++) {
        const tv_user *u = &db->users[i];
        put_int(&w, u->id); put_str(&w, u->email); put_str(&w, u->name);
        put(&w, u->salt, 16); put(&w, u->hash, 32); put_str(&w, u->prefs);
    }
    put_int(&w, db->chat_count);
    for (i = 0; i < db->chat_count; i++) {
        const tv_chat *c = &db->chats[i];
        put_int(&w, c->id); put_int(&w, c->kind); put_str(&w, c->title); put_int(&w, c->member_count);
        for (j = 0; j < c->member_count; j++) {
            put_int(&w, c->members[j].user); put_int(&w, c->members[j].last_read);
            put_int(&w, c->members[j].pinned); put_str(&w, c->members[j].draft);
        }
    }
    put_int(&w, db->msg_count);
    for (i = 0; i < db->msg_count; i++) {
        const tv_msg *m = &db->msgs[i];
        put_int(&w, m->id); put_int(&w, m->chat); put_int(&w, m->author); put_int(&w, m->time);
        put_int(&w, m->reply_to); put_int(&w, m->edited); put_str(&w, m->text); put_int(&w, m->like_count);
        for (j = 0; j < m->like_count; j++) put_int(&w, m->likes[j]);
    }
    if (!w.failed) { tv_sha256(w.data, w.size, sum); put(&w, sum, 32); }
    if (w.failed) { free(w.data); return NULL; }
    *size = w.size;
    return w.data;
}

typedef struct { const uint8_t *p, *end; int failed; } reader;

static void get(reader *r, void *out, size_t n) {
    if (r->failed || (size_t)(r->end - r->p) < n) { r->failed = 1; memset(out, 0, n); return; }
    memcpy(out, r->p, n);
    r->p += n;
}
static int64_t get_int(reader *r) {
    uint8_t b[8];
    uint64_t v = 0;
    int i;
    get(r, b, 8);
    for (i = 0; i < 8; i++) v |= (uint64_t)b[i] << (8 * i);
    return (int64_t)v;
}
/* Количество элементов не может превышать число оставшихся байт. */
static int get_count(reader *r) {
    int64_t n = get_int(r);
    if (n < 0 || n > r->end - r->p || n > 10000000) { r->failed = 1; return 0; }
    return (int)n;
}
static char *get_str(reader *r) {
    int n = get_count(r);
    char *s = malloc((size_t)n + 1);
    if (!s) { r->failed = 1; return NULL; }
    get(r, s, (size_t)n);
    s[n] = 0;
    return s;
}
static void get_name(reader *r, char out[TV_NAME_MAX]) {
    char *s = get_str(r);
    if (s && strlen(s) < TV_NAME_MAX) strcpy(out, s); else r->failed = 1;
    free(s);
}

tv_db *tv_deserialize(const uint8_t *data, size_t size) {
    uint8_t sum[32];
    reader r;
    tv_db *db;
    int i, j, n;
    if (!data || size < 37 || memcmp(data, "TALV1", 5)) return NULL;
    tv_sha256(data, size - 32, sum);
    if (memcmp(sum, data + size - 32, 32)) return NULL;
    r.p = data + 5; r.end = data + size - 32; r.failed = 0;
    db = tv_new();
    if (!db) return NULL;
    db->next_id = get_int(&r);
    free(db->prefs);
    db->prefs = get_str(&r);

    n = get_count(&r);
    for (i = 0; i < n && !r.failed; i++) {
        tv_user u;
        memset(&u, 0, sizeof u);
        u.id = get_int(&r); get_name(&r, u.email); get_name(&r, u.name);
        get(&r, u.salt, 16); get(&r, u.hash, 32); u.prefs = get_str(&r);
        if (!grow((void **)&db->users, db->user_count, &db->user_cap, sizeof u)) { free(u.prefs); r.failed = 1; break; }
        db->users[db->user_count++] = u;
    }
    n = get_count(&r);
    for (i = 0; i < n && !r.failed; i++) {
        tv_chat c;
        int members;
        memset(&c, 0, sizeof c);
        c.id = get_int(&r); c.kind = (int)get_int(&r); get_name(&r, c.title);
        members = get_count(&r);
        c.members = calloc(members ? (size_t)members : 1, sizeof *c.members);
        if (!c.members || !grow((void **)&db->chats, db->chat_count, &db->chat_cap, sizeof c)) {
            free(c.members); r.failed = 1; break;
        }
        for (j = 0; j < members && !r.failed; j++) {
            tv_member *m = &c.members[c.member_count++];
            m->user = get_int(&r); m->last_read = get_int(&r); m->pinned = (int)get_int(&r); m->draft = get_str(&r);
        }
        db->chats[db->chat_count++] = c;
    }
    n = get_count(&r);
    for (i = 0; i < n && !r.failed; i++) {
        tv_msg m;
        int likes;
        memset(&m, 0, sizeof m);
        m.id = get_int(&r); m.chat = get_int(&r); m.author = get_int(&r); m.time = get_int(&r);
        m.reply_to = get_int(&r); m.edited = (int)get_int(&r); m.text = get_str(&r);
        likes = get_count(&r);
        m.likes = calloc(likes ? (size_t)likes : 1, sizeof *m.likes);
        if (!m.likes || !grow((void **)&db->msgs, db->msg_count, &db->msg_cap, sizeof m)) {
            free(m.likes); free(m.text); r.failed = 1; break;
        }
        for (j = 0; j < likes && !r.failed; j++) m.likes[m.like_count++] = get_int(&r);
        db->msgs[db->msg_count++] = m;
    }
    if (r.failed || r.p != r.end) { tv_free(db); return NULL; }
    db->revision = 0;
    return db;
}

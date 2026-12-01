/* Ядро Talvi на C: аккаунты, чаты, сообщения и их сохранение. Без интерфейса и сети. */
#ifndef TALVI_CORE_H
#define TALVI_CORE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define TV_NAME_MAX 120      /* байт UTF-8, с нулём */
#define TV_TEXT_MAX 8000     /* байт UTF-8, без нуля */
#define TV_BOT_ID 0          /* автор сообщений встроенного помощника */

typedef enum { TV_SAVED = 1, TV_DIRECT, TV_GROUP, TV_BOT } tv_kind;

typedef enum {
    TV_OK = 0, TV_BAD_EMAIL = -1, TV_EMAIL_TAKEN = -2, TV_BAD_PASSWORD = -3, TV_BAD_NAME = -4,
    TV_NO_MEMORY = -5
} tv_error;

typedef struct {
    int64_t id;
    char email[TV_NAME_MAX];
    char name[TV_NAME_MAX];
    uint8_t salt[16], hash[32];
    char *prefs;
} tv_user;

typedef struct { int64_t user, last_read; int pinned; char *draft; } tv_member;

typedef struct {
    int64_t id;
    int kind;
    char title[TV_NAME_MAX];
    tv_member *members;
    int member_count;
} tv_chat;

typedef struct {
    int64_t id, chat, author, time, reply_to;
    int edited;
    int64_t *likes;
    int like_count;
    char *text;
} tv_msg;

typedef struct {
    tv_user *users; int user_count, user_cap;
    tv_chat *chats; int chat_count, chat_cap;
    tv_msg *msgs;   int msg_count, msg_cap;   /* по возрастанию id */
    int64_t next_id;
    char *prefs;                              /* общие настройки приложения */
    uint64_t revision;                        /* растёт при каждом изменении */
} tv_db;

tv_db *tv_new(void);
void tv_free(tv_db *db);

/* Возвращает id пользователя (>0) или tv_error (<0). salt: 16 случайных байт. */
int64_t tv_register(tv_db *db, const char *email, const char *name, const char *password,
                    const uint8_t salt[16], int64_t now);
int64_t tv_login(const tv_db *db, const char *email, const char *password); /* 0 — неверно */
int tv_check_password(const tv_db *db, int64_t user, const char *password);
int tv_set_name(tv_db *db, int64_t user, const char *name);            /* TV_OK или tv_error */
int tv_set_password(tv_db *db, int64_t user, const char *old_password, const char *new_password,
                    const uint8_t salt[16]);                          /* TV_OK или tv_error */

tv_user *tv_find_user(const tv_db *db, int64_t id);
tv_user *tv_find_email(const tv_db *db, const char *email);
tv_chat *tv_find_chat(const tv_db *db, int64_t id);
tv_msg *tv_find_msg(const tv_db *db, int64_t id);
tv_member *tv_find_member(const tv_chat *chat, int64_t user);

int64_t tv_open_direct(tv_db *db, int64_t me, int64_t other);          /* 0 — ошибка */
int64_t tv_create_group(tv_db *db, const char *title, int64_t owner, const int64_t *others, int n);

int64_t tv_send(tv_db *db, int64_t chat, int64_t author, const char *text, int64_t reply_to, int64_t now);
int tv_edit(tv_db *db, int64_t msg, int64_t user, const char *text);   /* только автор */
int tv_delete(tv_db *db, int64_t msg, int64_t user);                   /* только автор или в личном чате */
int tv_toggle_like(tv_db *db, int64_t msg, int64_t user);
int tv_clear_chat(tv_db *db, int64_t chat, int64_t user);              /* кроме групп */
int tv_leave_group(tv_db *db, int64_t chat, int64_t user);             /* пустая группа удаляется */

const tv_msg *tv_last_msg(const tv_db *db, int64_t chat);
int tv_unread(const tv_db *db, int64_t chat, int64_t user);
void tv_mark_read(tv_db *db, int64_t chat, int64_t user);
void tv_set_pinned(tv_db *db, int64_t chat, int64_t user, int pinned);
void tv_set_draft(tv_db *db, int64_t chat, int64_t user, const char *draft);
void tv_set_prefs(tv_db *db, int64_t user, const char *prefs);         /* user=0 — общие */

uint8_t *tv_serialize(const tv_db *db, size_t *size);                  /* освободить free() */
tv_db *tv_deserialize(const uint8_t *data, size_t size);               /* NULL — файл повреждён */

void tv_sha256(const void *data, size_t size, uint8_t out[32]);
void tv_pbkdf2(const char *password, const uint8_t *salt, size_t salt_size, uint32_t rounds, uint8_t out[32]);

#ifdef __cplusplus
}
#endif
#endif

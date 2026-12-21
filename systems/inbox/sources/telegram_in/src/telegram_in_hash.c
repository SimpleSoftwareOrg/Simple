#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

static void put_i64(core_buf_t *buf, int64_t value) {
    uint64_t magnitude = value < 0 ? (uint64_t)(-(value + 1)) + 1U : (uint64_t)value;
    if (value < 0) core_buf_put_char(buf, '-');
    core_buf_put_u64(buf, magnitude);
}

static bool hash_one(const char *prefix, int64_t first, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[TELEGRAM_IN_KEY_PREIMAGE_BYTES];
    core_buf_t buf;
    if (out_hash == NULL || !core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    put_i64(&buf, first);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

static bool hash_two(const char *prefix, int64_t first, int64_t second, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[TELEGRAM_IN_KEY_PREIMAGE_BYTES];
    core_buf_t buf;
    if (out_hash == NULL || !core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    put_i64(&buf, first);
    core_buf_put_char(&buf, ':');
    put_i64(&buf, second);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

bool telegram_in_chat_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_one("tg:chat:", chat_id, out_hash);
}

bool telegram_in_msg_hash(int64_t chat_id, int64_t message_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_two("tg:msg:", chat_id, message_id, out_hash);
}

bool telegram_in_thread_hash(int64_t chat_id, int64_t thread_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_two("tg:thread:", chat_id, thread_id, out_hash);
}

bool telegram_in_reply_hash(int64_t chat_id, int64_t reply_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_two("tg:reply:", chat_id, reply_id, out_hash);
}

bool telegram_in_from_hash(int64_t from_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_one("tg:from:", from_id, out_hash);
}

bool telegram_in_channel_sender_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_one("tg:channel:", chat_id, out_hash);
}

bool telegram_in_text_hash(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    if (out_hash == NULL) return false;
    if (text.len > 0 && text.ptr == NULL) return false;
    return sha256_of(text.len > 0 ? text.ptr : "", text.len, out_hash);
}

static void telegram_in_wipe_room(char *room, size_t count) {
    volatile char *cursor = room;
    for (size_t index = 0; index < count; index++) cursor[index] = 0;
}

bool telegram_in_chat_blob_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES], uint32_t *out_bytes) {
    char room[TELEGRAM_IN_KEY_PREIMAGE_BYTES];
    core_buf_t buf;
    size_t len;
    uint32_t len_u32 = 0;
    bool hashed = false;
    if (out_hash == NULL || out_bytes == NULL || !core_buf_init(&buf, room, sizeof room)) return false;
    put_i64(&buf, chat_id);
    len = core_buf_len(&buf);
    if (!core_buf_overflow(&buf) && len >= 1U && len <= SOURCES_TELEGRAM_SEND_CHAT_MAX_BYTES) {
        memcpy(&len_u32, &len, sizeof len_u32);
        hashed = sha256_of(core_buf_cstr(&buf), len, out_hash);
        if (hashed) *out_bytes = len_u32;
    }
    telegram_in_wipe_room(room, sizeof room);
    return hashed;
}

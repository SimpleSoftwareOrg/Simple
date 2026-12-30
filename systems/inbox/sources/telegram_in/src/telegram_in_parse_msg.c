#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

static bool key_is(const jpull_tok_t *tok, const char *name) {
    return !tok->overlong && core_str_eq(tok->text, core_str_from_cstr(name));
}

static bool chat_type_allowed(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr("private")) ||
           core_str_eq(text, core_str_from_cstr("group")) ||
           core_str_eq(text, core_str_from_cstr("supergroup")) ||
           core_str_eq(text, core_str_from_cstr("channel"));
}

static bool handle_chat_key(telegram_in_reader *reader, telegram_in_msg *msg) {
    bool is_id = key_is(&reader->tok, "id");
    bool is_type = key_is(&reader->tok, "type");
    jpull_kind_t kind = telegram_in_next_tok(reader);
    if (is_id) {
        if (!telegram_in_read_i64(reader, kind, &msg->chat_id)) return false;
        msg->has_chat = 1;
        return true;
    }
    if (is_type) {
        core_str_t value;
        if (!telegram_in_read_str(reader, kind, &value) || !chat_type_allowed(value)) return false;
        msg->has_chat_type = 1;
        return true;
    }
    return telegram_in_skip_value(reader, kind);
}

static bool parse_chat(telegram_in_reader *reader, telegram_in_msg *msg) {
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY || !handle_chat_key(reader, msg)) return false;
    }
}

static bool parse_id_object(telegram_in_reader *reader, const char *field_name, int64_t *out_id, uint8_t *out_has) {
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        bool match = key_is(&reader->tok, field_name);
        kind = telegram_in_next_tok(reader);
        if (match) {
            if (!telegram_in_read_i64(reader, kind, out_id)) return false;
            *out_has = 1;
        } else if (!telegram_in_skip_value(reader, kind)) {
            return false;
        }
    }
}

static void store_text_span(const telegram_in_reader *reader, uint32_t raw_len, bool is_text, telegram_in_msg *msg) {
    uint64_t text_off = reader->tok.offset;
    size_t text_len = reader->tok.text.len;
    memcpy(&msg->text_offset, &text_off, sizeof msg->text_offset);
    memcpy(&msg->text_bytes, &text_len, sizeof msg->text_bytes);
    msg->text_raw_bytes = raw_len;
    msg->has_text = 1;
    if (is_text) msg->used_text_key = 1;
}

static bool capture_text(const telegram_in_reader *reader, core_str_t body, bool is_text, telegram_in_msg *msg) {
    uint32_t raw_len;
    if (!is_text && msg->used_text_key != 0) return true;
    if (reader->tok.overlong) {
        msg->has_text = 0;
        return true;
    }
    if (reader->tok.text.len == 0) return true;
    if (reader->tok.text.len > (size_t)SOURCES_TEXT_BYTES_MAX ||
        reader->tok.offset > (uint64_t)SOURCES_TEXT_BYTES_MAX) return false;
    raw_len = telegram_in_raw_str_len(body, reader->tok.offset);
    if (raw_len == 0 || !telegram_in_text_hash(reader->tok.text, msg->text_hash)) return false;
    store_text_span(reader, raw_len, is_text, msg);
    return true;
}

static bool parse_nested_field(telegram_in_reader *reader, const jpull_tok_t *key,
                               jpull_kind_t kind, telegram_in_msg *msg) {
    if (key_is(key, "chat")) return kind == JP_BEGIN_OBJ && parse_chat(reader, msg);
    if (key_is(key, "from")) return kind == JP_BEGIN_OBJ && parse_id_object(reader, "id", &msg->from_id, &msg->has_from);
    if (key_is(key, "reply_to_message")) {
        return kind == JP_BEGIN_OBJ && parse_id_object(reader, "message_id", &msg->reply_id, &msg->has_reply);
    }
    return telegram_in_skip_value(reader, kind);
}

static bool parse_scalar_field(const telegram_in_reader *reader, const jpull_tok_t *key,
                               jpull_kind_t kind, telegram_in_msg *msg) {
    if (key_is(key, "message_id")) {
        if (!telegram_in_read_i64(reader, kind, &msg->message_id) || msg->message_id < 0) return false;
        msg->has_message_id = 1;
        return true;
    }
    if (key_is(key, "date")) {
        if (!telegram_in_read_i64(reader, kind, &msg->date_utc) || msg->date_utc < 0) return false;
        msg->has_date = 1;
        return true;
    }
    if (key_is(key, "message_thread_id")) {
        if (!telegram_in_read_i64(reader, kind, &msg->thread_id) || msg->thread_id < 0) return false;
        msg->has_thread = 1;
        return true;
    }
    return false;
}

static bool is_scalar_key(const jpull_tok_t *key) {
    return key_is(key, "message_id") || key_is(key, "date") || key_is(key, "message_thread_id");
}

static bool handle_msg_key(telegram_in_reader *reader, const jpull_tok_t *key, core_str_t body, telegram_in_msg *msg) {
    jpull_kind_t kind = telegram_in_next_tok(reader);
    if (key_is(key, "text") || key_is(key, "caption")) {
        if (kind != JP_STRING) return false;
        return capture_text(reader, body, key_is(key, "text"), msg);
    }
    if (is_scalar_key(key)) return parse_scalar_field(reader, key, kind, msg);
    return parse_nested_field(reader, key, kind, msg);
}

static bool save_key(const telegram_in_reader *reader, char room[TELEGRAM_IN_KEY_ROOM_BYTES], jpull_tok_t *out_key) {
    *out_key = reader->tok;
    if (reader->tok.overlong || reader->tok.text.len >= TELEGRAM_IN_KEY_ROOM_BYTES) {
        out_key->overlong = true;
        out_key->text = (core_str_t){NULL, 0};
        return true;
    }
    memcpy(room, reader->tok.text.ptr, reader->tok.text.len);
    room[reader->tok.text.len] = '\0';
    out_key->text = (core_str_t){room, reader->tok.text.len};
    return true;
}

static bool derive_hashes(telegram_in_msg *msg) {
    bool thread_ok;
    bool sender_ok;
    if (!telegram_in_chat_hash(msg->chat_id, msg->chat_hash)) return false;
    if (!telegram_in_msg_hash(msg->chat_id, msg->message_id, msg->ext_id_hash)) return false;
    if (msg->has_thread != 0 && msg->thread_id > 0) {
        thread_ok = telegram_in_thread_hash(msg->chat_id, msg->thread_id, msg->thread_key_hash);
    } else if (msg->has_reply != 0 && msg->reply_id >= 0) {
        thread_ok = telegram_in_reply_hash(msg->chat_id, msg->reply_id, msg->thread_key_hash);
    } else {
        memcpy(msg->thread_key_hash, msg->chat_hash, SOURCES_HASH_BYTES);
        thread_ok = true;
    }
    sender_ok = msg->has_from != 0 ? telegram_in_from_hash(msg->from_id, msg->sender_hash)
                                   : telegram_in_channel_sender_hash(msg->chat_id, msg->sender_hash);
    return thread_ok && sender_ok;
}

static uint8_t finalize_message(telegram_in_msg *msg) {
    if (msg->has_chat == 0 || msg->has_chat_type == 0 || msg->has_message_id == 0) return TELEGRAM_IN_MSG_DROP;
    if (!derive_hashes(msg)) return TELEGRAM_IN_MSG_BAD;
    return msg->has_text == 0 ? TELEGRAM_IN_MSG_NO_TEXT : TELEGRAM_IN_MSG_OK;
}

uint8_t telegram_in_parse_message(telegram_in_reader *reader, core_str_t body, telegram_in_msg *msg) {
    char key_room[TELEGRAM_IN_KEY_ROOM_BYTES];
    jpull_tok_t key;
    memset(msg, 0, sizeof *msg);
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !save_key(reader, key_room, &key)) return TELEGRAM_IN_MSG_BAD;
        if (!handle_msg_key(reader, &key, body, msg)) return TELEGRAM_IN_MSG_BAD;
    }
    return finalize_message(msg);
}

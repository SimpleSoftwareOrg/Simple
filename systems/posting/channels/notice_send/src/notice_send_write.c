#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/channels/notice_send/notice_send.h"

static const char STAFF_KEY[] = "TELEGRAM_STAFF_BOT_TOKEN";

static bool clean_text(core_str_t text, char *clean) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_NOTICE_TEXT_MAX) return false;
    memcpy(clean, text.ptr, text.len);
    for (size_t place = 0u; place < text.len; place++) {
        unsigned char byte = 0u;
        memcpy(&byte, clean + place, 1u);
        if (core_ascii_control(byte) && byte != '\n') clean[place] = ' ';
    }
    return true;
}

static bool write_json(const notice_send_letter *letter, char *clean, core_buf_t *json) {
    json_writer_t writer;
    if (!clean_text(letter->text, clean) || !json_w_init(&writer, json)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("chat_id"));
    json_w_i64(&writer, letter->chat_id);
    json_w_key(&writer, core_str_from_cstr("text"));
    json_w_string(&writer, (core_str_t){.ptr = clean, .len = letter->text.len});
    json_w_key(&writer, core_str_from_cstr("link_preview_options"));
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("is_disabled"));
    json_w_bool(&writer, true);
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool write_wire(notice_send_page *page, core_str_t json) {
    core_buf_t wire;
    cred_writer writer = {.out = &wire};
    size_t len;
    if (!core_buf_init(&wire, page->wire, sizeof page->wire)) return false;
    cred_put_literal(&writer, json);
    len = core_buf_len(&wire);
    if (core_buf_overflow(&wire) || writer.depth != 0u || len > sizeof page->wire) return false;
    memcpy(&page->wire_bytes, &len, sizeof page->wire_bytes);
    return true;
}

static bool write_path(notice_send_page *page) {
    core_buf_t path;
    cred_writer writer = {.out = &path};
    size_t len;
    if (!core_buf_init(&path, page->path, sizeof page->path)) return false;
    cred_put_literal(&writer, core_str_from_cstr("/bot"));
    cred_put_name(&writer, CRED_SECRET, core_str_from_cstr(STAFF_KEY));
    cred_put_literal(&writer, core_str_from_cstr("/sendMessage"));
    len = core_buf_len(&path);
    if (core_buf_overflow(&path) || writer.depth != 0u || len > sizeof page->path) return false;
    memcpy(&page->path_bytes, &len, sizeof page->path_bytes);
    return true;
}

bool notice_send_write(const notice_send_letter *letter, notice_send_page *page) {
    core_buf_t json;
    if (!core_buf_init(&json, page->body, sizeof page->body) || !write_json(letter, page->clean, &json)) return false;
    return write_wire(page, (core_str_t){.ptr = page->body, .len = core_buf_len(&json)}) && write_path(page);
}

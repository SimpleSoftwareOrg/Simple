#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/pageread/tests/kit.h"
#include "lib/drv/pageread/src/pageread_narrow.h"

static unsigned char kit_wire[sizeof(kit_ask_head) + PAGEREAD_WANTED_MOST];
static char kit_page[READSIM_INBOUND_CAP];

kit_ask pageread_kit_question(uint8_t kind, uint8_t role, const char *name) {
    return (kit_ask){.kind = kind, .role = role, .name = name, .host = "form.test.example", .path = "/new"};
}

static uint16_t kit_append(unsigned char *out, uint32_t *used, const char *text) {
    size_t len = text != NULL ? strlen(text) : 0u;
    if (len > 0u) {
        memcpy(out + *used, text, len);
    }
    uint32_t grown = 0u;
    uint16_t put = 0u;
    (void)pageread_narrow_u32(len, &grown);
    (void)pageread_narrow_u16(len, &put);
    *used += grown;
    return put;
}

static void kit_append_byte(unsigned char *out, uint32_t *used, uint8_t byte) {
    out[*used] = byte;
    *used += 1u;
}

static void kit_append_length(unsigned char *out, uint32_t *used, const char *text) {
    uint8_t len = 0u;
    (void)pageread_narrow_u8(strlen(text), &len);
    kit_append_byte(out, used, len);
}

static uint16_t kit_since(uint32_t from, uint32_t used) {
    uint16_t len = 0u;
    (void)pageread_narrow_u16(used - from, &len);
    return len;
}

static uint16_t kit_append_items(unsigned char *out, uint32_t *used, const kit_ask *ask) {
    uint32_t from = *used;
    for (size_t index = 0u; index <= PAGEREAD_ITEMS_MOST && ask->items[index].name != NULL; index++) {
        kit_append_byte(out, used, ask->items[index].role);
        kit_append_length(out, used, ask->items[index].name);
        (void)kit_append(out, used, ask->items[index].name);
    }
    return kit_since(from, *used);
}

static uint16_t kit_append_frame(unsigned char *out, uint32_t *used, const char *frame) {
    uint32_t from = *used;
    if (frame != NULL) {
        kit_append_length(out, used, frame);
        (void)kit_append(out, used, frame);
    }
    return kit_since(from, *used);
}

static void kit_fill_fixed(const kit_ask *ask, pageread_wanted *fixed) {
    fixed->kind = ask->kind;
    fixed->role = ask->role;
    fixed->mark_role = ask->mark_role;
    fixed->flags = ask->has_at ? PAGEREAD_FLAG_AT : 0u;
    if (ask->needs_focus) {
        fixed->flags = PAGEREAD_FLAG_FOCUSED;
    }
    if (ask->on_start_page) {
        fixed->flags |= PAGEREAD_FLAG_START_PAGE;
    }
    fixed->at_x = ask->at_x;
    fixed->at_y = ask->at_y;
    fixed->text_offset = ask->text_offset;
    fixed->text_len = ask->text_len;
    if (ask->text != NULL) {
        (void)pageread_kit_store(ask->text, fixed->text_hash);
    }
}

uint32_t pageread_kit_wire(const kit_ask *ask, uint64_t request_num, unsigned char *out) {
    pageread_wanted fixed;
    uint32_t used = PAGEREAD_WANTED_BYTES;
    memset(&fixed, 0, sizeof fixed);
    fixed.request_num = request_num;
    kit_fill_fixed(ask, &fixed);
    fixed.name_len = kit_append(out, &used, ask->name);
    fixed.host_len = kit_append(out, &used, ask->host);
    fixed.path_len = kit_append(out, &used, ask->path);
    fixed.mark_len = kit_append(out, &used, ask->mark);
    fixed.link_host_len = kit_append(out, &used, ask->link_host);
    fixed.link_path_len = kit_append(out, &used, ask->link_path);
    fixed.items_len = kit_append_items(out, &used, ask);
    fixed.frames_len = kit_append_frame(out, &used, ask->frame);
    memcpy(out, &fixed, sizeof fixed);
    return used;
}

bool pageread_kit_ask_now(const kit_ask *ask, uint64_t request_num) {
    kit_ask_head head = {0u, 0u};
    head.len = pageread_kit_wire(ask, request_num, kit_wire + sizeof head);
    memcpy(kit_wire, &head, sizeof head);
    if (!pageread_kit_push(KIT_ASK_WANTED, kit_wire, KIT_HEAD_BYTES + head.len) || !pageread_kit_run()) {
        return false;
    }
    pageread_kit_turn();
    return true;
}

bool pageread_kit_cancel(void) {
    pageread_cancel cancel = {1u};
    return pageread_kit_push(KIT_ASK_CANCEL, &cancel, sizeof cancel) && pageread_kit_run();
}

uint32_t pageread_kit_number(void) {
    uint32_t number = 0u;
    (void)readsim_asked(&pageread_kit.reader, &number);
    return number;
}

static size_t kit_line_count(const char *items) {
    size_t lines = 0u;
    for (const char *next = items; *next != '\0'; next++) {
        lines += *next == '\n' ? 1u : 0u;
    }
    return lines;
}

bool pageread_kit_say_page(uint32_t number, const char *url, const char *items) {
    core_buf_t page;
    (void)core_buf_init(&page, kit_page, sizeof kit_page);
    core_buf_put_str(&page, core_str_from_cstr("{\"page\":2,\"ask\":"));
    core_buf_put_u64(&page, number);
    core_buf_put_str(&page, core_str_from_cstr(",\"url\":\""));
    core_buf_put_str(&page, core_str_from_cstr(url));
    core_buf_put_str(&page, core_str_from_cstr("\",\"items\":"));
    core_buf_put_u64(&page, kit_line_count(items));
    core_buf_put_str(&page, core_str_from_cstr("}\n"));
    core_buf_put_str(&page, core_str_from_cstr(items));
    core_buf_put_str(&page, core_str_from_cstr("{\"end\":"));
    core_buf_put_u64(&page, kit_line_count(items));
    core_buf_put_str(&page, core_str_from_cstr("}\n"));
    return !core_buf_overflow(&page) && readsim_say(&pageread_kit.reader, kit_page, core_buf_len(&page));
}

const char *pageread_kit_item(const char *role, const char *name, const char *box, const char *more) {
    static char items[KIT_TEXTS][KIT_TEXT_BYTES];
    static size_t next;
    const char *parts[] = {"{\"role\":\"", role, "\",\"name\":\"", name, "\",\"box\":[", box, "]", more, "}\n"};
    core_buf_t item;
    next = (next + 1u) % KIT_TEXTS;
    (void)core_buf_init(&item, items[next], KIT_TEXT_BYTES);
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        core_buf_put_str(&item, core_str_from_cstr(parts[index]));
    }
    return items[next];
}

const char *pageread_kit_page(const char *one, const char *two, const char *three) {
    static char pages[KIT_TEXTS][KIT_TEXT_BYTES];
    static size_t next;
    const char *parts[] = {one, two, three};
    core_buf_t page;
    next = (next + 1u) % KIT_TEXTS;
    (void)core_buf_init(&page, pages[next], KIT_TEXT_BYTES);
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0] && parts[index] != NULL; index++) {
        core_buf_put_str(&page, core_str_from_cstr(parts[index]));
    }
    return pages[next];
}

const pageread_done *pageread_kit_last(void) {
    const kit_panel_state *state = pageread_kit_state();
    return state->count > 0u ? &state->done[state->count - 1u] : NULL;
}

bool pageread_kit_answered(uint64_t request_num, uint8_t outcome) {
    const pageread_done *last = pageread_kit_last();
    return last != NULL && last->request_num == request_num && last->outcome == outcome;
}

uint8_t pageread_kit_judge(const kit_ask *ask, const char *url, const char *items) {
    static uint64_t request_num;
    request_num++;
    uint32_t before = pageread_kit_state()->count;
    if (!pageread_kit_ask_now(ask, request_num) || !pageread_kit_say_page(pageread_kit_number(), url, items)) {
        return 0u;
    }
    pageread_kit_turn();
    (void)pageread_kit_run();
    bool one = pageread_kit_state()->count == before + 1u && pageread_kit_last()->request_num == request_num;
    return one ? pageread_kit_last()->outcome : 0u;
}

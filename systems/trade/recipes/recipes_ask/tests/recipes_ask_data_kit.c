#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"

#include <stdlib.h>
#include <string.h>

bool recipes_ask_kit_reply_of(call_reply *fixed, const unsigned char **tail) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t last = recipes_ask_bench_outputs();
    if (last == 0u || recipes_ask_bench_output_kind(last - 1u) != RECIPES_CALL_REPLY) return false;
    if (!recipes_ask_bench_output_payload(last - 1u, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return false;
    memcpy(fixed, payload, sizeof *fixed);
    if (bytes - CALL_REPLY_BYTES != fixed->bytes) return false;
    *tail = payload + CALL_REPLY_BYTES;
    return true;
}

bool recipes_ask_kit_send(uint16_t tool, uint64_t conn, const char *arguments, recipes_ask_kit_reply *reply) {
    uint32_t length = recipes_ask_bench_length(arguments);
    call_request call = bench_call(tool, length);
    call.ticket.conn = conn;
    if (recipes_ask_bench_send(&call, arguments, length) != EVTEST_OK) return false;
    if (!recipes_ask_kit_reply_of(&reply->fixed, &reply->tail)) return false;
    return reply->fixed.conn == conn;
}

bool recipes_ask_kit_open(uint16_t tool, const char *arguments, call_reply *fixed, rows_data *data) {
    recipes_ask_kit_reply reply = {0};
    if (!recipes_ask_kit_send(tool, RECIPES_ASK_KIT_PAGE_CONN, arguments, &reply)) return false;
    *fixed = reply.fixed;
    if (reply.fixed.overflow != 0u || reply.fixed.is_error != 0u) return false;
    return rows_data_open(data, reply.tail, reply.fixed.bytes, &recipes_ask_product_table);
}

bool recipes_ask_kit_bytes_hold(const unsigned char *bytes, uint32_t length, const char *mark) {
    uint32_t mark_len = recipes_ask_bench_length(mark);
    if (mark_len == 0u || mark_len > length) return false;
    for (uint32_t place = 0; place + mark_len <= length; place++) {
        if (memcmp(bytes + place, mark, mark_len) == 0) return true;
    }
    return false;
}

bool recipes_ask_kit_text_is(const rows_data *data, rows_place place, const char *name, const char *wanted) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t value = rows_data_text(data, place, core_str_from_cstr(name), digits);
    if (value.ptr == NULL && value.len == 0u) return false;
    return core_str_eq(value, core_str_from_cstr(wanted));
}

bool recipes_ask_kit_text_absent(const rows_data *data, rows_place place, const char *name) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t value = rows_data_text(data, place, core_str_from_cstr(name), digits);
    return value.ptr == NULL && value.len == 0u;
}

uint32_t recipes_ask_kit_count_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

static bool recipes_ask_kit_row_shape(const rows_data *data, rows_place place, uint16_t wanted) {
    uint32_t shape = 0;
    if (place.start + 3u > data->bytes) return false;
    shape = (uint32_t)data->tail[place.start + 1u] | ((uint32_t)data->tail[place.start + 2u] << 8u);
    return data->tail[place.start] == ROWS_TAG_ROW && shape == wanted;
}

static uint32_t recipes_ask_kit_skip_item(const unsigned char *tail, uint32_t limit, uint32_t offset) {
    uint8_t tag = tail[offset];
    uint32_t len = 0;
    if (tag == ROWS_TAG_ROW) return offset + 3u;
    if (tag == ROWS_TAG_LITERAL && offset + 3u <= limit) {
        len = (uint32_t)tail[offset + 1u] | ((uint32_t)tail[offset + 2u] << 8u);
        return offset + 3u + len;
    }
    if ((tag == ROWS_TAG_TEXT || tag == ROWS_TAG_SPACED || tag == ROWS_TAG_DATA_TEXT) && offset + 4u <= limit) {
        len = (uint32_t)tail[offset + 2u] | ((uint32_t)tail[offset + 3u] << 8u);
        return offset + 4u + len;
    }
    if (tag == ROWS_TAG_MASKED && offset + 5u <= limit) {
        len = (uint32_t)tail[offset + 3u] | ((uint32_t)tail[offset + 4u] << 8u);
        return offset + 5u + len;
    }
    return offset + 10u;
}

static uint32_t recipes_ask_kit_part_end(const rows_data *data, uint32_t start, uint32_t limit) {
    uint32_t offset = start + 3u;
    while (offset < limit && data->tail[offset] != ROWS_TAG_ROW) {
        offset = recipes_ask_kit_skip_item(data->tail, limit, offset);
    }
    return offset;
}

static bool recipes_ask_kit_take_part(const rows_data *data, rows_place candidate, uint32_t *seen, uint32_t wanted) {
    if (!recipes_ask_kit_row_shape(data, candidate, RECIPES_ASK_SHAPE_PART)) return false;
    if (*seen == wanted) return true;
    (*seen)++;
    return false;
}

bool recipes_ask_kit_part_at(const rows_data *data, rows_place parent, uint32_t wanted_index, rows_place *found) {
    uint32_t offset = parent.start + 3u;
    uint32_t seen = 0;
    while (offset < parent.end) {
        if (data->tail[offset] != ROWS_TAG_ROW) {
            offset = recipes_ask_kit_skip_item(data->tail, parent.end, offset);
            continue;
        }
        rows_place candidate = {.start = offset, .end = recipes_ask_kit_part_end(data, offset, parent.end)};
        if (recipes_ask_kit_take_part(data, candidate, &seen, wanted_index)) {
            *found = candidate;
            return true;
        }
        offset = candidate.end;
    }
    return false;
}

uint32_t recipes_ask_kit_part_count(const rows_data *data, rows_place parent) {
    rows_place found = {0};
    uint32_t count = 0;
    while (recipes_ask_kit_part_at(data, parent, count, &found)) count++;
    return count;
}

void recipes_ask_kit_deleted_item(uint32_t pos_id, uint32_t group, const char *name) {
    uint32_t groups[RECIPES_KEEP_GROUPS] = {group, 0, 0, 0};
    recipes_ask_kit_marked_item(pos_id, POS_STATUS_DELETED, groups, name);
}

void recipes_ask_kit_marked_item(uint32_t pos_id, uint8_t status, const uint32_t groups[RECIPES_KEEP_GROUPS], const char *name) {
    pos_put_item item = {.pos_id = pos_id, .price_cents = 500, .status = status};
    pos_put_name named = {.pos_id = pos_id};
    uint32_t length = recipes_ask_bench_length(name);
    uint8_t count = 0;
    for (uint8_t index = 0; index < RECIPES_KEEP_GROUPS; index++) {
        item.groups[index] = groups[index];
        if (groups[index] != 0u) count = index + 1u;
    }
    item.n_groups = count;
    if (length > sizeof named.name) length = sizeof named.name;
    if (length > 0u) memcpy(named.name, name, length);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM, &item, sizeof item);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM_NAME, &named, sizeof named);
}

void recipes_ask_kit_marked_article(uint32_t product, int32_t pack_milli, const char *eik, const char *code) {
    recipes_book *book = recipes_ask_bench_book();
    recipes_link link = {.stock = product, .pack_milli = pack_milli,
                         .unit = product >= RECIPES_KEEP_OWN_STOCK_MIN ? RECIPES_UNIT_ML : RECIPES_UNIT_PIECE};
    uint32_t eik_len = recipes_ask_bench_length(eik);
    uint32_t code_len = recipes_ask_bench_length(code);
    if (book->link_count >= RECIPES_KEEP_LINKS) return;
    if (eik_len > sizeof link.eik) eik_len = sizeof link.eik;
    if (code_len > sizeof link.code) code_len = sizeof link.code;
    if (eik_len > 0u) memcpy(link.eik, eik, eik_len);
    if (code_len > 0u) memcpy(link.code, code, code_len);
    book->links[book->link_count] = link;
    book->link_count++;
}

static void recipes_ask_kit_must(bool holds) {
    if (!holds) abort();
}

static void recipes_ask_kit_check_read_page(const call_reply *fixed, const unsigned char *tail) {
    rows_data data;
    rows_place found = {0};
    if (fixed->is_error != 0u) {
        recipes_ask_kit_must(fixed->bytes == 0u && rows_look_why(fixed) == NULL);
        return;
    }
    recipes_ask_kit_must(rows_data_open(&data, tail, fixed->bytes, &recipes_ask_product_table));
    recipes_ask_kit_must(!rows_data_unnamed(&data, &found) && !rows_data_idless(&data, &found));
}

void recipes_ask_kit_check_page(const call_request *call, const char *text, uint32_t length) {
    call_request page_call = *call;
    call_reply fixed = {0};
    const unsigned char *tail = NULL;
    bool is_data_read = call->ticket.tool == RECIPES_TOOL_GET || call->ticket.tool == RECIPES_TOOL_LIST;
    page_call.ticket.conn = RECIPES_ASK_KIT_PAGE_CONN;
    recipes_ask_kit_must(recipes_ask_bench_send(&page_call, text, length) == EVTEST_OK);
    recipes_ask_kit_must(recipes_ask_kit_reply_of(&fixed, &tail));
    recipes_ask_kit_must(fixed.conn == RECIPES_ASK_KIT_PAGE_CONN && fixed.overflow == 0u && fixed.bytes <= ROWS_TAIL_MAX);
    if (is_data_read) {
        recipes_ask_kit_check_read_page(&fixed, tail);
        return;
    }
    recipes_ask_kit_must(fixed.is_error == 1u);
    recipes_ask_kit_must(fixed.bytes == 0u || strcmp(rows_look_why(&fixed), "not on a page yet") == 0);
}

bool recipes_ask_kit_cells_ok(const rows_data *data, rows_place place, const recipes_ask_kit_cell_want *wants, size_t count) {
    for (size_t index = 0; index < count; index++) {
        bool matched = wants[index].wanted == NULL
                           ? recipes_ask_kit_text_absent(data, place, wants[index].name)
                           : recipes_ask_kit_text_is(data, place, wants[index].name, wants[index].wanted);
        if (!matched) return false;
    }
    return true;
}

bool recipes_ask_kit_next_cells(const rows_data *data, rows_place *row, const recipes_ask_kit_cell_want *wants, size_t count) {
    return rows_data_next(data, row) && recipes_ask_kit_cells_ok(data, *row, wants, count);
}

bool recipes_ask_kit_part_open(const rows_data *data, rows_place row, const char *wanted) {
    rows_place part = {0};
    if (!recipes_ask_kit_part_at(data, row, 0, &part)) return false;
    return wanted == NULL ? recipes_ask_kit_text_absent(data, part, "open")
                          : recipes_ask_kit_text_is(data, part, "open", wanted);
}

bool recipes_ask_kit_empty_list(const char *arguments) {
    call_reply fixed = {0};
    rows_data data;
    return recipes_ask_kit_open(RECIPES_TOOL_LIST, arguments, &fixed, &data) && fixed.bytes == 0u && fixed.is_error == 0u;
}

bool recipes_ask_kit_not_yet(uint16_t tool, const char *arguments) {
    recipes_ask_kit_reply reply = {0};
    if (!recipes_ask_kit_send(tool, RECIPES_ASK_KIT_PAGE_CONN, arguments, &reply)) return false;
    return reply.fixed.is_error == 1u && strcmp(rows_look_why(&reply.fixed), "not on a page yet") == 0;
}

static uint32_t recipes_ask_kit_parse_id(const char **cursor) {
    uint32_t number = 0;
    while ((unsigned char)**cursor >= '0' && (unsigned char)**cursor <= '9') {
        unsigned char digit = (unsigned char)**cursor;
        number = number * 10u + (uint32_t)(digit - '0');
        (*cursor)++;
    }
    return number;
}

uint32_t recipes_ask_kit_text_ids(const char *text, uint32_t *ids, uint32_t cap) {
    uint32_t count = 0;
    const char *cursor = text;
    if (strcmp(text, "No products match.\n") == 0) return 0;
    while (*cursor != 0 && count < cap) {
        if (strncmp(cursor, "More: offset ", 13) == 0) break;
        ids[count] = recipes_ask_kit_parse_id(&cursor);
        count++;
        while (*cursor != 0 && *cursor != '\n') cursor++;
        if (*cursor == '\n') cursor++;
    }
    return count;
}

void recipes_ask_kit_seed_count(uint32_t total) {
    for (uint32_t index = 0; index < total; index++) {
        bench_item(1000u + index, BENCH_GROUP_DRINKS, "Drink");
    }
}

bool recipes_ask_kit_list_expect(uint32_t total, uint32_t rows_want, uint32_t rest_want) {
    call_reply fixed = {0};
    rows_data data;
    recipes_ask_kit_seed_count(total);
    if (!recipes_ask_bench_preset() || !recipes_ask_kit_open(RECIPES_TOOL_LIST, "{}", &fixed, &data)) return false;
    return recipes_ask_kit_count_rows(&data) == rows_want && rows_data_rest(&data, (rows_place){0, data.bytes}, 2) == rest_want;
}

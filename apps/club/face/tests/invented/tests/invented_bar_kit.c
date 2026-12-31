#include "apps/club/face/tests/invented/tests/invented_bar_kit.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/foreign/house_foreign.h"

enum { INVENTED_BAR_MICROS = 1000000, INVENTED_BAR_SYSTEM = 6u, INVENTED_BAR_SLOT = 1u };

typedef struct invented_bar_call_ctx {
    const ev_module *module;
    const ev_view *view;
    const ev_head *head;
    const void *payload;
    void *scratch;
    uint32_t scratch_bytes;
    uint16_t expected_kind;
    uint16_t reserved;
} invented_bar_call_ctx;

static unsigned char *invented_bar_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    invented_bar_reply *reply = out->host;
    reply->reserves++;
    if (length > sizeof reply->raw) {
        return NULL;
    }
    reply->kind = kind;
    reply->raw_bytes = length;
    return reply->raw;
}

static void invented_bar_commit(ev_out *out) {
    invented_bar_reply *reply = out->host;
    reply->commits++;
}

static void *invented_bar_scratch(ev_out *out, uint32_t *bytes) {
    invented_bar_reply *reply = out->host;
    *bytes = reply->scratch_bytes;
    return reply->scratch;
}

static void invented_bar_fold_role(house_roles_book *roles, uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &house_roles_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1u, .time_us = (int64_t)INVENTED_NOW_S * INVENTED_BAR_MICROS};
    for (uint16_t index = 0u; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) {
            fold->fold(roles, &head, payload);
            return;
        }
    }
}

static void invented_bar_add_person(house_roles_book *roles, uint32_t number, const invented_person *person) {
    unsigned char buffer[INVENTED_BAR_ARGS_MAX];
    size_t name_len = strlen(person->name);
    size_t email_len = strlen(person->email);
    people_added added = {.person = number, .name_bytes = testfit_u16(name_len), .email_bytes = testfit_u16(email_len)};
    uint32_t total = testfit_u32(sizeof added + name_len + email_len);
    if (total > sizeof buffer) {
        return;
    }
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &added, sizeof added);
    memcpy(buffer + sizeof added, person->name, name_len);
    memcpy(buffer + sizeof added + name_len, person->email, email_len);
    invented_bar_fold_role(roles, HOUSE_FOREIGN_PEOPLE_ADDED, buffer, total);
}

void invented_bar_seed_roles(invented_bar_world *world) {
    unsigned char buffer[INVENTED_BAR_ARGS_MAX];
    size_t email_len = strlen(invented_people[0].email);
    people_owners_seeded seeded = {.count = 1u, .email_1_bytes = testfit_u8(email_len)};
    ev_started started = {.starts = 1u};
    memset(&world->roles, 0, sizeof world->roles);
    for (uint32_t index = 0u; index < INVENTED_PEOPLE; index++) {
        invented_bar_add_person(&world->roles, index + 1u, &invented_people[index]);
    }
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &seeded, sizeof seeded);
    memcpy(buffer + sizeof seeded, invented_people[0].email, email_len);
    invented_bar_fold_role(&world->roles, HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, buffer,
                           testfit_u32(sizeof seeded + email_len));
    invented_bar_fold_role(&world->roles, EV_KIND_STARTED, &started, sizeof started);
}

invented_knowhow_stores invented_bar_stores(invented_bar_world *world) {
    return (invented_knowhow_stores){&world->book, &world->text, &world->receipts};
}

invented_knowhow_stores invented_bar_copy_stores(invented_bar_world *world) {
    return (invented_knowhow_stores){&world->book_copy, &world->text_copy, &world->receipts_copy};
}

bool invented_bar_load_all(invented_bar_world *world, invented_words words) {
    invented_knowhow_stores stores = invented_bar_stores(world);
    invented_bar_seed_roles(world);
    memset(&world->sold, 0, sizeof world->sold);
    return invented_menu_fill(words, &world->menu) && invented_recipes_fill(words, &world->recipes) &&
           invented_knowhow_fill(words, &stores);
}

static const ev_out_ops invented_bar_out_ops = {.reserve = invented_bar_reserve, .commit = invented_bar_commit, .scratch = invented_bar_scratch};

static bool invented_bar_run(invented_bar_reply *reply, const invented_bar_call_ctx *ctx) {
    ev_out out = {.ops = &invented_bar_out_ops, .host = reply};
    memset(reply, 0, sizeof *reply);
    reply->scratch = ctx->scratch;
    reply->scratch_bytes = ctx->scratch_bytes;
    memset(ctx->scratch, 0, ctx->scratch_bytes);
    const ev_handler *handler = &ctx->module->handlers[0];
    handler->handle(ctx->view, ctx->head, ctx->payload, &out);
    if (reply->commits != 1u || reply->kind != ctx->expected_kind || reply->raw_bytes < CALL_REPLY_BYTES) {
        return false;
    }
    memcpy(&reply->fixed, reply->raw, sizeof reply->fixed);
    reply->tail = reply->raw + CALL_REPLY_BYTES;
    return reply->raw_bytes - CALL_REPLY_BYTES == reply->fixed.bytes &&
           reply->fixed.conn == INVENTED_BAR_PAGE_CONN && reply->fixed.overflow == 0u;
}

static call_request invented_bar_request(uint16_t tool, uint32_t person, uint32_t args_bytes) {
    return (call_request){
        .ticket = {.conn = INVENTED_BAR_PAGE_CONN, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON},
        .starts = 1u,
        .address = {.system = INVENTED_BAR_SYSTEM, .slot = INVENTED_BAR_SLOT},
        .args_bytes = args_bytes};
}

bool invented_bar_ask_products(invented_bar_world *world, uint8_t include_retired) {
    pos_answered_products event = {.call = invented_bar_request(POS_TOOL_LIST_PRODUCTS, 1u, 0u),
                                   .outcome = POS_OUTCOME_READ,
                                   .include_retired = include_retired};
    unsigned char payload[sizeof event];
    const ev_view_read reads[1] = {{.state = &world->menu, .bytes = sizeof world->menu}};
    ev_view view = {.reads = reads, .read_count = 1u};
    ev_head head = {.len = sizeof event, .kind = POS_ANSWERED_PRODUCTS, .seq = 1u, .time_us = 1};
    invented_bar_call_ctx ctx = {&view_products_module, &view, &head, payload, &world->products_scratch,
                                 sizeof world->products_scratch, POS_CALL_REPLY, 0u};
    memcpy(payload, &event, sizeof event);
    return invented_bar_run(&world->reply, &ctx);
}

bool invented_bar_ask_product_changes(invented_bar_world *world, uint32_t key) {
    pos_answered_products event = {.call = invented_bar_request(POS_TOOL_GET_PRODUCT_CHANGE, 1u, 0u),
                                   .outcome = POS_OUTCOME_READ,
                                   .key = key};
    unsigned char payload[sizeof event];
    const ev_view_read reads[1] = {{.state = &world->menu, .bytes = sizeof world->menu}};
    ev_view view = {.reads = reads, .read_count = 1u};
    ev_head head = {.len = sizeof event, .kind = POS_ANSWERED_PRODUCTS, .seq = 1u, .time_us = 1};
    invented_bar_call_ctx ctx = {&view_products_module, &view, &head, payload, &world->products_scratch,
                                 sizeof world->products_scratch, POS_CALL_REPLY, 0u};
    memcpy(payload, &event, sizeof event);
    return invented_bar_run(&world->reply, &ctx);
}

bool invented_bar_ask_categories(invented_bar_world *world) {
    pos_answered_categories event = {.call = invented_bar_request(POS_TOOL_LIST_CATEGORIES, 1u, 0u),
                                     .outcome = POS_OUTCOME_READ};
    unsigned char payload[sizeof event];
    const ev_view_read reads[1] = {{.state = &world->menu, .bytes = sizeof world->menu}};
    ev_view view = {.reads = reads, .read_count = 1u};
    ev_head head = {.len = sizeof event, .kind = POS_ANSWERED_CATEGORIES, .seq = 1u, .time_us = 1};
    invented_bar_call_ctx ctx = {&view_categories_module, &view, &head, payload, &world->categories_scratch,
                                 sizeof world->categories_scratch, POS_CALL_REPLY, 0u};
    memcpy(payload, &event, sizeof event);
    return invented_bar_run(&world->reply, &ctx);
}

bool invented_bar_ask_recipes(invented_bar_world *world, uint16_t tool, const char *arguments) {
    uint32_t args_len = testfit_u32(strlen(arguments));
    call_request call = invented_bar_request(tool, 1u, args_len);
    unsigned char payload[sizeof call];
    const ev_view_read reads[2] = {{.state = &world->recipes, .bytes = sizeof world->recipes},
                                   {.state = &world->sold, .bytes = sizeof world->sold}};
    ev_view view = {.reads = reads, .read_count = 2u, .tail = (const unsigned char *)arguments, .tail_bytes = args_len};
    ev_head head = {.len = testfit_u32(sizeof call) + args_len, .kind = RECIPES_CALL_ASKED, .seq = 1u, .time_us = 1};
    invented_bar_call_ctx ctx = {&recipes_ask_module, &view, &head, payload, &world->recipes_scratch,
                                 sizeof world->recipes_scratch, RECIPES_CALL_REPLY, 0u};
    memcpy(payload, &call, sizeof call);
    return invented_bar_run(&world->reply, &ctx);
}

bool invented_bar_ask_knowhow(invented_bar_world *world, uint16_t tool, uint32_t person, const char *arguments) {
    uint32_t args_len = testfit_u32(strlen(arguments));
    call_request call = invented_bar_request(tool, person, args_len);
    unsigned char payload[sizeof call];
    const ev_view_read reads[4] = {{.state = &world->roles, .bytes = sizeof world->roles},
                                   {.state = &world->book, .bytes = sizeof world->book},
                                   {.state = &world->text, .bytes = sizeof world->text},
                                   {.state = &world->receipts, .bytes = sizeof world->receipts}};
    ev_view view = {.reads = reads, .read_count = 4u, .tail = (const unsigned char *)arguments, .tail_bytes = args_len};
    ev_head head = {.len = testfit_u32(sizeof call) + args_len,
                    .kind = KNOWHOW_CALL_ASKED,
                    .seq = 1u,
                    .time_us = (int64_t)INVENTED_NOW_S * INVENTED_BAR_MICROS};
    invented_bar_call_ctx ctx = {&knowhow_ask_module, &view, &head, payload, &world->knowhow_scratch,
                                 sizeof world->knowhow_scratch, KNOWHOW_CALL_REPLY, 0u};
    memcpy(payload, &call, sizeof call);
    return invented_bar_run(&world->reply, &ctx);
}

bool invented_bar_open_table(const invented_bar_world *world, const rows_table *table, rows_data *data) {
    rows_place found = {0};
    if (world->reply.fixed.is_error != 0u || !rows_table_told(table)) {
        return false;
    }
    if (!rows_data_open(data, world->reply.tail, world->reply.fixed.bytes, table)) {
        return false;
    }
    return !rows_data_unnamed(data, &found) && !rows_data_idless(data, &found);
}

static core_str_t invented_bar_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool invented_bar_write_array(invented_bar_world *world, const rows_data *data, core_buf_t *out) {
    rows_words words = {.place = world->clean,
                        .capacity = sizeof world->clean,
                        .shown = invented_bar_shown,
                        .broken = core_str_from_cstr("?")};
    json_writer_t writer;
    rows_place place = {0};
    bool written = true;
    if (!core_buf_init(out, world->json, sizeof world->json) || !json_w_init(&writer, out)) {
        return false;
    }
    json_w_begin_array(&writer);
    while (written && rows_data_next(data, &place)) {
        written = rows_data_write(data, place, &words, &writer);
    }
    json_w_end_array(&writer);
    return written && json_w_ok(&writer);
}

bool invented_bar_json_valid(invented_bar_world *world, const rows_data *data) {
    core_buf_t out;
    core_arena_t arena;
    const json_value_t *root = NULL;
    if (!invented_bar_write_array(world, data, &out)) {
        return false;
    }
    if (!core_arena_init(&arena, world->arena, sizeof world->arena)) {
        return false;
    }
    return json_parse(&arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}) == JSON_OK && json_type(root) == JSON_ARRAY;
}

uint32_t invented_bar_count_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0u;
    while (rows_data_next(data, &place)) {
        count++;
    }
    return count;
}

bool invented_bar_find_row(const rows_data *data, const char *wanted_id, rows_place *found) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    core_str_t wanted = core_str_from_cstr(wanted_id);
    while (rows_data_next(data, &place)) {
        core_str_t value = rows_data_text(data, place, core_str_from_cstr("id"), digits);
        if (value.ptr != NULL && core_str_eq(value, wanted)) {
            *found = place;
            return true;
        }
    }
    return false;
}

bool invented_bar_cell_eq(const rows_data *data, rows_place place, const char *column, const char *expected) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t value = rows_data_text(data, place, core_str_from_cstr(column), digits);
    return value.ptr != NULL && core_str_eq(value, core_str_from_cstr(expected));
}

bool invented_bar_cell_absent(const rows_data *data, rows_place place, const char *column) {
    char digits[ROWS_DIGITS_BYTES];
    return rows_data_text(data, place, core_str_from_cstr(column), digits).ptr == NULL;
}

bool invented_bar_bytes_contain(const unsigned char *bytes, uint32_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || needle_len > length) {
        return false;
    }
    for (uint32_t place = 0u; place + needle_len <= length; place++) {
        if (memcmp(bytes + place, needle, needle_len) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t invented_bar_skip_item(const unsigned char *tail, uint32_t limit, uint32_t offset) {
    uint8_t tag = tail[offset];
    uint32_t length = 0u;
    if (tag == ROWS_TAG_ROW) {
        return offset + 3u;
    }
    if (tag == ROWS_TAG_LITERAL && offset + 3u <= limit) {
        length = (uint32_t)tail[offset + 1u] | ((uint32_t)tail[offset + 2u] << 8u);
        return offset + 3u + length;
    }
    if ((tag == ROWS_TAG_TEXT || tag == ROWS_TAG_SPACED || tag == ROWS_TAG_DATA_TEXT) && offset + 4u <= limit) {
        length = (uint32_t)tail[offset + 2u] | ((uint32_t)tail[offset + 3u] << 8u);
        return offset + 4u + length;
    }
    if (tag == ROWS_TAG_MASKED && offset + 5u <= limit) {
        length = (uint32_t)tail[offset + 3u] | ((uint32_t)tail[offset + 4u] << 8u);
        return offset + 5u + length;
    }
    return offset + 10u;
}

static uint32_t invented_bar_subrow_end(const rows_data *data, uint32_t start, uint32_t limit) {
    uint32_t offset = start + 3u;
    while (offset < limit && data->tail[offset] != ROWS_TAG_ROW) {
        offset = invented_bar_skip_item(data->tail, limit, offset);
    }
    return offset;
}

static bool invented_bar_shape_is(const rows_data *data, uint32_t start, uint16_t shape) {
    uint32_t found = 0u;
    if (start + 3u > data->bytes || data->tail[start] != ROWS_TAG_ROW) {
        return false;
    }
    found = (uint32_t)data->tail[start + 1u] | ((uint32_t)data->tail[start + 2u] << 8u);
    return found == shape;
}

bool invented_bar_subrow_at(const rows_data *data, rows_place parent, invented_bar_subrow_query query,
                            rows_place *found) {
    uint32_t offset = parent.start + 3u;
    uint32_t seen = 0u;
    while (offset < parent.end) {
        if (data->tail[offset] != ROWS_TAG_ROW) {
            offset = invented_bar_skip_item(data->tail, parent.end, offset);
            continue;
        }
        rows_place candidate = {.start = offset, .end = invented_bar_subrow_end(data, offset, parent.end)};
        if (invented_bar_shape_is(data, offset, query.shape) && seen == query.wanted) {
            *found = candidate;
            return true;
        }
        seen += invented_bar_shape_is(data, offset, query.shape) ? 1u : 0u;
        offset = candidate.end;
    }
    return false;
}

bool invented_bar_expect_cells(const rows_data *data, const invented_bar_cell_want *wants, size_t count) {
    rows_place row = {0};
    for (size_t index = 0u; index < count; index++) {
        if (!invented_bar_find_row(data, wants[index].row_id, &row)) {
            return false;
        }
        bool matched = wants[index].value == NULL
                           ? invented_bar_cell_absent(data, row, wants[index].column)
                           : invented_bar_cell_eq(data, row, wants[index].column, wants[index].value);
        if (!matched) {
            return false;
        }
    }
    return true;
}

uint32_t invented_bar_count_lines(core_str_t text) {
    uint32_t lines = text.len > 0u ? 1u : 0u;
    for (size_t index = 0u; index < text.len; index++) {
        lines += text.ptr[index] == '\n' ? 1u : 0u;
    }
    return lines;
}

bool invented_bar_stores_match_copy(const invented_bar_world *world) {
    return memcmp(&world->menu, &world->menu_copy, sizeof world->menu) == 0 &&
           memcmp(&world->recipes, &world->recipes_copy, sizeof world->recipes) == 0 &&
           memcmp(&world->book, &world->book_copy, sizeof world->book) == 0 &&
           memcmp(&world->text, &world->text_copy, sizeof world->text) == 0 &&
           memcmp(&world->receipts, &world->receipts_copy, sizeof world->receipts) == 0;
}

bool invented_bar_reply_hides(const invented_bar_reply *reply, const char *first, const char *second) {
    return !invented_bar_bytes_contain(reply->raw, reply->raw_bytes, first) &&
           !invented_bar_bytes_contain(reply->raw, reply->raw_bytes, second);
}

bool invented_bar_table_ok(invented_bar_world *world, const rows_table *table, uint32_t want_rows, uint64_t want_rest) {
    rows_data data;
    if (!invented_bar_open_table(world, table, &data)) {
        return false;
    }
    return invented_bar_count_rows(&data) == want_rows &&
           rows_data_rest(&data, (rows_place){0u, data.bytes}, table->shape) == want_rest &&
           invented_bar_json_valid(world, &data);
}

uint32_t invented_bar_count_subrows(const rows_data *data, rows_place parent, uint16_t shape) {
    rows_place found = {0};
    uint32_t count = 0u;
    while (invented_bar_subrow_at(data, parent, (invented_bar_subrow_query){count, shape, 0u}, &found)) {
        count++;
    }
    return count;
}

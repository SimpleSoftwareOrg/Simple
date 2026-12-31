#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum {
    WE_SHAPE = 11,
    WE_KEY_ID = 1,
    WE_KEY_BODY = 2,
    WE_COUNT_TWELVE = 12,
    WE_ARENA_BYTES = 1048576,
    WE_NOW = 1766750400,
    WE_MAX_QUOTES = 8192
};

typedef struct we_subject {
    core_str_t body;
    core_str_t second;
    uint32_t rows;
    uint8_t reserved[4];
} we_subject;

typedef struct we_state {
    we_subject subject;
    pageblocks_bound bounds[WE_COUNT_TWELVE];
    pageblocks_block blocks[WE_COUNT_TWELVE];
    pageblocks_ask ask;
    pageblocks_asks asks;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    core_buf_t lines;
    uint32_t block_count;
    uint8_t slot_states[WE_COUNT_TWELVE * SCREENBLOCK_SOURCES];
    bool slot_cuts[WE_COUNT_TWELVE * SCREENBLOCK_SOURCES];
    uint8_t reserved[4];
} we_state;

static pageblocks we_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char we_arena[WE_ARENA_BYTES];
static char we_lines[PAGEBLOCKS_LINES_BYTES];
static char we_text[WE_MAX_QUOTES + 1];
static char we_extra[WE_MAX_QUOTES + 1];
static we_state we_one;

static const rows_field we_columns[2] = {
    {.name = "id", .shape = WE_SHAPE, .key = WE_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body",
     .shape = WE_SHAPE,
     .key = WE_KEY_BODY,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Body"},
};
static const rows_table we_table = {.columns = we_columns, .shape = WE_SHAPE, .column_count = 2};
static const pageaddress_row we_addresses[] = {{.name = "/", .pattern = "/", .title = "Today", .thing = "today"}};
static const may_area we_area_rows[1] = {{.number = 1, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"}};
static const may_areas we_areas = {.rows = we_area_rows, .count = 1};
static const may_need we_need_rows[WE_COUNT_TWELVE] = {
    {.action = "long.r0", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r1", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "long.r2", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r3", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "long.r4", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r5", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "long.r6", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r7", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "long.r8", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r9", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "long.r10", .kind = MAY_BASIC, .rule = MAY_ALL}, {.action = "long.r11", .kind = MAY_BASIC, .rule = MAY_ALL},
};
static const may_need *const we_need_parts[] = {we_need_rows};
static const size_t we_need_counts[] = {WE_COUNT_TWELVE};
static const may_needs we_needs = {.parts = we_need_parts, .part_counts = we_need_counts, .part_count = 1, .areas = &we_areas};
static screenblock_need we_classes[BLOCKS_CLASS_ROWS];
static const char *const we_class_words[BLOCKS_CLASS_ROWS] = {"this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const face_look we_looks[WE_COUNT_TWELVE] = {
    {.read = "long.r0", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r1", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r2", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r3", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r4", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r5", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r6", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r7", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r8", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r9", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r10", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "long.r11", .thing = &we_table, .way = FACE_COLLECT, .class = FACE_QUIET},
};
static const char *const we_also_id[] = {"id"};
static const face_source we_srcs[WE_COUNT_TWELVE] = {
    {.name = "items", .look = &we_looks[0], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[1], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[2], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[3], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[4], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[5], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[6], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[7], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[8], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[9], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[10], .also = we_also_id, .also_count = 1},
    {.name = "items", .look = &we_looks[11], .also = we_also_id, .also_count = 1},
};
static const screendoc_read we_doc_reads[WE_COUNT_TWELVE] = {
    {.name = "long.r0", .table = &we_table, .says = "body"}, {.name = "long.r1", .table = &we_table, .says = "body"},
    {.name = "long.r2", .table = &we_table, .says = "body"}, {.name = "long.r3", .table = &we_table, .says = "body"},
    {.name = "long.r4", .table = &we_table, .says = "body"}, {.name = "long.r5", .table = &we_table, .says = "body"},
    {.name = "long.r6", .table = &we_table, .says = "body"}, {.name = "long.r7", .table = &we_table, .says = "body"},
    {.name = "long.r8", .table = &we_table, .says = "body"}, {.name = "long.r9", .table = &we_table, .says = "body"},
    {.name = "long.r10", .table = &we_table, .says = "body"}, {.name = "long.r11", .table = &we_table, .says = "body"},
};
static const screendoc_rules we_docs = {.reads = we_doc_reads, .read_count = WE_COUNT_TWELVE};
static const pageblocks_words we_words[] = {{.name = "Items", .area = "items", .calm = "None.", .one = "item", .many = "items"}};
static const char *const we_documents[WE_COUNT_TWELVE] = {
    "{\"surfaceId\":\"i0\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r0\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r1\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i2\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r2\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i3\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r3\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i4\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r4\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i5\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r5\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i6\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r6\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i7\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r7\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i8\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r8\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i9\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r9\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i10\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r10\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
    "{\"surfaceId\":\"i11\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"I\",\"icon\":\"home\",\"sources\":{\"items\":{\"read\":\"long.r11\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}",
};

static screenblock_drawn we_drawn[WE_COUNT_TWELVE];
static pageblocks_part we_parts[WE_COUNT_TWELVE];

static void we_fill_rows(rows *builder, const void *subject) {
    const we_subject *data = subject;
    for (uint32_t index = 0; index < data->rows; index++) {
        rows_begin(builder, WE_SHAPE);
        rows_unsigned_data(builder, WE_KEY_ID, index + 1);
        rows_text_data(builder, WE_KEY_BODY, index == 0 ? data->body : data->second);
    }
}

static bool we_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const we_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = state->asking.now_s, .person = state->person};
    return true;
}

static pageblocks_found we_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    we_state *state = context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Items"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    for (uint32_t index = 0; index < state->block_count; index++) plan->blocks[index] = state->blocks[index];
    plan->block_count = state->block_count;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state we_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const we_state *state = context;
    (void)ask;
    rows_reply reply = {.fill = we_fill_rows, .subject = &state->subject, .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static const pageblocks_asks_ops we_asks_ops = {.now = we_now, .plan = we_plan, .read = we_read};

static we_state *we_setup(ctest_t *test, uint32_t count) {
    static const char *const names[WE_COUNT_TWELVE] = {"i0", "i1", "i2", "i3", "i4", "i5", "i6", "i7", "i8", "i9", "i10", "i11"};
    static const char *const block_keys[WE_COUNT_TWELVE] = {"b1", "b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "b11", "b12"};
    we_state *state = &we_one;
    core_arena_t arena;
    memset(state, 0, sizeof *state);
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        we_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    state->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    state->asking = (may_asking){.person = &state->person, .now_s = WE_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    state->ask = (pageblocks_ask){.asking = &state->asking, .address = core_str_from_cstr("/"), .now_utc = WE_NOW, .wide = 900};
    state->rules = (pageblocks_rules){.addresses = we_addresses, .address_count = 1, .documents = &we_docs, .needs = &we_needs,
                                      .classes = we_classes, .class_words = we_class_words, .base_offset_s = 7200};
    state->asks = (pageblocks_asks){.context = state, .ops = &we_asks_ops, .rules = &state->rules};
    state->block_count = count;
    (void)core_arena_init(&arena, we_arena, sizeof we_arena);
    for (uint16_t index = 0; index < count; index++) {
        we_drawn[index] = (screenblock_drawn){.name = names[index], .document = we_documents[index], .sources = &we_srcs[index],
                                              .number = (uint16_t)(index + 1), .source_count = 1};
        we_parts[index] = (pageblocks_part){.drawn = &we_drawn[index], .words = we_words};
        CHECK(test, pageblocks_bind(&state->bounds[index], &we_parts[index], &we_docs, &arena));
        state->blocks[index] = (pageblocks_block){.bound = &state->bounds[index], .key = core_str_from_cstr(block_keys[index]),
                                                  .title = core_str_from_cstr("Items")};
    }
    return state;
}

static pageblocks_turn we_run(we_state *state) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    uint32_t steps = 0;
    memset(we_lines, 0, sizeof we_lines);
    if (!core_buf_init(&state->lines, we_lines, sizeof we_lines)) return PAGEBLOCKS_BROKEN;
    if (!pageblocks_open(&we_look, we_arena, sizeof we_arena) || !pageblocks_begin(&we_look, &state->ask, &state->asks)) return PAGEBLOCKS_BROKEN;
    while (turn == PAGEBLOCKS_MORE && steps < BLOCKS_STEPS_MAX) {
        turn = pageblocks_step(&we_look, &state->lines);
        if (turn == PAGEBLOCKS_MORE) {
            for (uint32_t index = 0; index < state->block_count; index++) {
                uint32_t slot = index * SCREENBLOCK_SOURCES;
                state->slot_states[slot] = we_look.slots[slot].state;
                state->slot_cuts[slot] = we_look.slots[slot].cut;
            }
        }
        steps++;
    }
    return turn;
}

static void t_text_bytes_limit_tells_failure_or_cut(ctest_t *test) {
    we_state *state = we_setup(test, 1);
    memset(we_text, '"', WE_MAX_QUOTES);
    state->subject.body = (core_str_t){.ptr = we_text, .len = WE_MAX_QUOTES};
    state->subject.rows = 1;
    CHECK_EQ_U64(test, we_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->slot_states[0], SCREENFRAME_FAILED);
    CHECK(test, strstr(we_lines, "could not be read just now.") != NULL);
    state = we_setup(test, 1);
    memset(we_text, 'a', 8192);
    memset(we_extra, 'b', 8192);
    state->subject.body = (core_str_t){.ptr = we_text, .len = 8192};
    state->subject.second = (core_str_t){.ptr = we_extra, .len = 8192};
    state->subject.rows = 2;
    CHECK_EQ_U64(test, we_run(state), PAGEBLOCKS_DONE);
    CHECK(test, state->slot_states[0] == SCREENFRAME_ROWS && state->slot_cuts[0]);
    CHECK(test, strstr(we_lines, "more item") != NULL);
}

static void t_kept_bytes_at_twelve_sources_tells_failure(ctest_t *test) {
    we_state *state = we_setup(test, WE_COUNT_TWELVE);
    memset(we_text, 'x', 8192);
    state->subject.body = (core_str_t){.ptr = we_text, .len = 8192};
    state->subject.rows = 1;
    CHECK_EQ_U64(test, we_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->slot_states[0], SCREENFRAME_FAILED);
    CHECK(test, strstr(we_lines, "could not be read just now.") != NULL);
}

CTEST_SUITE("pageblocks_whole_edge", {"text_bytes_limit_tells_failure_or_cut", t_text_bytes_limit_tells_failure_or_cut},
            {"kept_bytes_at_twelve_sources_tells_failure", t_kept_bytes_at_twelve_sources_tells_failure})

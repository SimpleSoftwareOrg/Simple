#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum {
    PBD_SHAPE = 12,
    PBD_KEY_ID = 1,
    PBD_KEY_BODY = 2,
    PBD_KEY_NOTE = 3,
    PBD_BUF_BYTES = 16384,
    PBD_ARENA_BYTES = 1048576,
    PBD_PARSE_BYTES = 262144,
    PBD_NOW = 1766750400,
    PBD_MAX_BLOCKS = 2
};

static const char pbd_old_changed[] = "\n(This text holds signs that this page cannot show.)";
static const char pbd_cut_notice[] = "\n(The text goes on. This page cannot show all of it.)";

typedef struct pbd_block_data {
    core_str_t body;
    core_str_t note;
} pbd_block_data;

typedef struct pbd_state {
    pbd_block_data data[PBD_MAX_BLOCKS];
    uint64_t store;
    uint32_t steps;
    uint32_t bump_at;
    uint32_t block_count;
    bool slot_changed[PBD_MAX_BLOCKS];
    bool slot_cut[PBD_MAX_BLOCKS];
    bool use_drawn;
    uint8_t reserved[3];
    pageblocks_bound bound_one;
    pageblocks_bound bound_two;
    pageblocks_block blocks[PBD_MAX_BLOCKS];
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    screenframe_letters letters;
    core_str_t got_body[PBD_MAX_BLOCKS];
    core_str_t got_note[PBD_MAX_BLOCKS];
} pbd_state;

static pageblocks pbd_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbd_arena[PBD_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbd_parse[PBD_PARSE_BYTES];
static char pbd_lines[PAGEBLOCKS_LINES_BYTES];
static char pbd_input_one[PBD_BUF_BYTES];
static char pbd_input_two[PBD_BUF_BYTES];
static char pbd_input_three[PBD_BUF_BYTES];
static char pbd_input_four[PBD_BUF_BYTES];
static char pbd_out_body[PBD_MAX_BLOCKS][PBD_BUF_BYTES];
static char pbd_out_note[PBD_MAX_BLOCKS][PBD_BUF_BYTES];
static pbd_state pbd_one;

static const rows_field pbd_columns[3] = {
    {.name = "id", .shape = PBD_SHAPE, .key = PBD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body",
     .shape = PBD_SHAPE,
     .key = PBD_KEY_BODY,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Body"},
    {.name = "note",
     .shape = PBD_SHAPE,
     .key = PBD_KEY_NOTE,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Note"},
};
static const rows_table pbd_table = {.columns = pbd_columns, .shape = PBD_SHAPE, .column_count = 3};
static const pageaddress_row pbd_addresses[] = {{.name = "/", .pattern = "/", .title = "Today", .thing = "today"}};
static const may_area pbd_area_rows[1] = {{.number = 1, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"}};
static const may_areas pbd_areas = {.rows = pbd_area_rows, .count = 1};
static const may_need pbd_need_rows[2] = {
    {.action = "drawn.one", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "drawn.two", .kind = MAY_BASIC, .rule = MAY_ALL},
};
static const may_need *const pbd_need_parts[] = {pbd_need_rows};
static const size_t pbd_need_counts[] = {2};
static const may_needs pbd_needs = {.parts = pbd_need_parts, .part_counts = pbd_need_counts, .part_count = 1, .areas = &pbd_areas};
static screenblock_need pbd_classes[BLOCKS_CLASS_ROWS];
static const char *const pbd_class_words[BLOCKS_CLASS_ROWS] = {"this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const face_look pbd_look_one = {.read = "drawn.one", .thing = &pbd_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_look pbd_look_two = {.read = "drawn.two", .thing = &pbd_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const char *const pbd_also[] = {"id"};
static const face_source pbd_src_one[] = {{.name = "notes", .look = &pbd_look_one, .also = pbd_also, .also_count = 1}};
static const face_source pbd_src_two[] = {{.name = "notes", .look = &pbd_look_two, .also = pbd_also, .also_count = 1}};
static const screendoc_read pbd_doc_reads[2] = {
    {.name = "drawn.one", .table = &pbd_table, .says = "body"},
    {.name = "drawn.two", .table = &pbd_table, .says = "body"},
};
static const screendoc_rules pbd_docs = {.reads = pbd_doc_reads, .read_count = 2};
static const pageblocks_words pbd_words[] = {{.name = "Notes", .area = "notes", .calm = "None.", .one = "note", .many = "notes"}};
static const char pbd_doc_one[] =
    "{\"surfaceId\":\"one\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"drawn.one\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\",\"note\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"note\"}}]}";
static const char pbd_doc_two[] =
    "{\"surfaceId\":\"two\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"drawn.two\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\",\"note\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"note\"}}]}";
static const screenblock_drawn pbd_drawn_one = {.name = "one", .document = pbd_doc_one, .sources = pbd_src_one, .number = 1, .source_count = 1};
static const screenblock_drawn pbd_drawn_two = {.name = "two", .document = pbd_doc_two, .sources = pbd_src_two, .number = 2, .source_count = 1};
static const pageblocks_part pbd_part_one = {.drawn = &pbd_drawn_one, .words = pbd_words};
static const pageblocks_part pbd_part_two = {.drawn = &pbd_drawn_two, .words = pbd_words};

static void pbd_fill_rows(rows *builder, const void *subject) {
    const pbd_block_data *data = subject;
    rows_begin(builder, PBD_SHAPE);
    rows_unsigned_data(builder, PBD_KEY_ID, 1);
    rows_text_data(builder, PBD_KEY_BODY, data->body);
    rows_text_data(builder, PBD_KEY_NOTE, data->note);
}

static bool pbd_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const pbd_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = state->store, .now_ms = 1, .now_s = state->asking.now_s, .person = state->person};
    return true;
}

static pageblocks_found pbd_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pbd_state *state = context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Notes"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    for (uint32_t index = 0; index < state->block_count; index++) plan->blocks[index] = state->blocks[index];
    plan->block_count = state->block_count;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state pbd_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const pbd_state *state = context;
    (void)ask;
    uint32_t slot = strcmp(source->look->read, "drawn.two") == 0 ? 1 : 0;
    rows_reply reply = {.fill = pbd_fill_rows, .subject = &state->data[slot], .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static void pbd_init(void) {
    core_arena_t arena;
    if (pbd_one.bound_one.part != NULL) return;
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        pbd_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    pbd_one.letters = screenframe_kit_letters("regular");
    (void)core_arena_init(&arena, pbd_arena, sizeof pbd_arena);
    (void)pageblocks_bind(&pbd_one.bound_one, &pbd_part_one, &pbd_docs, &arena);
    (void)pageblocks_bind(&pbd_one.bound_two, &pbd_part_two, &pbd_docs, &arena);
}

static void pbd_copy_field(const json_value_t *obj, const char *name, char *dest, core_str_t *out) {
    core_str_t value = {0};
    if (json_get_str(json_obj_get(obj, core_str_from_cstr(name)), &value) && value.len < PBD_BUF_BYTES) {
        if (value.len > 0) memcpy(dest, value.ptr, value.len);
        dest[value.len] = '\0';
        *out = (core_str_t){.ptr = dest, .len = value.len};
    }
}

static void pbd_extract_block(const json_value_t *model, const char *key, uint32_t index) {
    const json_value_t *rows = json_obj_get(json_obj_get(json_obj_get(model, core_str_from_cstr(key)), core_str_from_cstr("notes")),
                                            core_str_from_cstr("rows"));
    if (rows == NULL || json_len(rows) == 0) return;
    const json_value_t *row = json_at(rows, 0);
    pbd_copy_field(row, "body", pbd_out_body[index], &pbd_one.got_body[index]);
    pbd_copy_field(row, "note", pbd_out_note[index], &pbd_one.got_note[index]);
}

static void pbd_parse_lines(void) {
    core_str_t rest = core_str_from_cstr(pbd_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        (void)core_arena_init(&arena, pbd_parse, sizeof pbd_parse);
        if (json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) != JSON_OK) continue;
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        if (model == NULL) continue;
        pbd_extract_block(model, "b1", 0);
        if (pbd_one.block_count > 1) pbd_extract_block(model, "b2", 1);
    }
}

static void pbd_setup(bool use_drawn, uint32_t block_count) {
    pbd_init();
    pbd_one.store = 1;
    pbd_one.steps = 0;
    pbd_one.bump_at = UINT32_MAX;
    pbd_one.use_drawn = use_drawn;
    pbd_one.block_count = block_count;
    memset(pbd_one.slot_changed, 0, sizeof pbd_one.slot_changed);
    memset(pbd_one.slot_cut, 0, sizeof pbd_one.slot_cut);
    memset(pbd_one.got_body, 0, sizeof pbd_one.got_body);
    memset(pbd_one.got_note, 0, sizeof pbd_one.got_note);
    pbd_one.blocks[0] = (pageblocks_block){.bound = &pbd_one.bound_one, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("One")};
    pbd_one.blocks[1] = (pageblocks_block){.bound = &pbd_one.bound_two, .key = core_str_from_cstr("b2"), .title = core_str_from_cstr("Two")};
    pbd_one.person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    pbd_one.asking = (may_asking){.person = &pbd_one.person, .now_s = PBD_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pbd_one.rules = (pageblocks_rules){
        .addresses = pbd_addresses,
        .address_count = 1,
        .documents = &pbd_docs,
        .needs = &pbd_needs,
        .classes = pbd_classes,
        .class_words = pbd_class_words,
        .letters = &pbd_one.letters,
        .drawn = use_drawn ? drawnsigns_of(core_str_from_cstr("01e92499b53c")) : NULL,
        .base_offset_s = 7200,
    };
}

static bool pbd_run_mode(bool open_first) {
    core_buf_t lines;
    pageblocks_ask ask = {.asking = &pbd_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBD_NOW, .wide = 900};
    static const pageblocks_asks_ops ops = {.now = pbd_now, .plan = pbd_plan, .read = pbd_read};
    pageblocks_asks asks = {.context = &pbd_one, .ops = &ops, .rules = &pbd_one.rules};
    memset(pbd_lines, 0, sizeof pbd_lines);
    if (!core_buf_init(&lines, pbd_lines, sizeof pbd_lines) || (open_first && !pageblocks_open(&pbd_look, pbd_arena, sizeof pbd_arena))) return false;
    if (!pageblocks_begin(&pbd_look, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        if (step == pbd_one.bump_at) pbd_one.store++;
        turn = pageblocks_step(&pbd_look, &lines);
        pbd_one.steps = step + 1;
        if (turn == PAGEBLOCKS_MORE) {
            pbd_one.slot_changed[0] = pbd_look.slots[0].words_changed;
            pbd_one.slot_cut[0] = pbd_look.slots[0].words_cut;
            pbd_one.slot_changed[1] = pbd_look.slots[SCREENBLOCK_SOURCES].words_changed;
            pbd_one.slot_cut[1] = pbd_look.slots[SCREENBLOCK_SOURCES].words_cut;
        }
    }
    pbd_parse_lines();
    return turn == PAGEBLOCKS_DONE;
}

static bool pbd_run(void) {
    return pbd_run_mode(true);
}

static void pbd_repeat(char *dest, const char *piece, uint32_t count, core_str_t *out) {
    size_t len = strlen(piece);
    for (uint32_t index = 0; index < count; index++) memcpy(dest + index * len, piece, len);
    dest[count * len] = '\0';
    *out = (core_str_t){.ptr = dest, .len = count * len};
}

static void pbd_set_one(const char *body, const char *note) {
    pbd_one.data[0].body = core_str_from_cstr(body);
    pbd_one.data[0].note = core_str_from_cstr(note);
}

static void pbd_test_browser_kept_with_drawn(ctest_t *test) {
    const char *items[] = {
        "\U0001f346",
        "\U0001f44f\U0001f3fd",
        "\U0001f468\u200d\U0001f469\u200d\U0001f467",
        "\u2764",
        "\u2764\ufe0f",
        "\U0001f1fa\U0001f1f8",
        "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f",
        "\u2192",
    };
    for (size_t index = 0; index < sizeof items / sizeof items[0]; index++) {
        pbd_setup(true, 1);
        pbd_set_one(items[index], "");
        CHECK(test, pbd_run());
        CHECK(test, !pbd_one.slot_changed[0]);
        CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, items[index], strlen(items[index]));
    }
}

static void pbd_test_browser_between_letters_without_drawn(ctest_t *test) {
    pbd_setup(false, 1);
    pbd_set_one("a\U0001f346b", "");
    const char *want = "a?b";
    size_t want_len = strlen(want) + strlen(pbd_old_changed);
    memcpy(pbd_input_one, want, strlen(want));
    memcpy(pbd_input_one + strlen(want), pbd_old_changed, strlen(pbd_old_changed));
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0]);
    CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, pbd_input_one, want_len);
}

static void pbd_test_keycaps_named(ctest_t *test) {
    const char *inputs[] = {"a1\u20e3b", "a1\ufe0f\u20e3b", "a#\u20e3b", "a#\ufe0f\u20e3b", "a*\u20e3b", "a*\ufe0f\u20e3b"};
    const char *wants[] = {
        "a?b\n(This page cannot show sign no. 2: keycap 1.)",
        "a?b\n(This page cannot show sign no. 2: keycap 1.)",
        "a?b\n(This page cannot show sign no. 2: keycap #.)",
        "a?b\n(This page cannot show sign no. 2: keycap #.)",
        "a?b\n(This page cannot show sign no. 2: keycap *.)",
        "a?b\n(This page cannot show sign no. 2: keycap *.)",
    };
    for (size_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        pbd_setup(true, 1);
        pbd_set_one(inputs[index], "");
        CHECK(test, pbd_run());
        CHECK(test, pbd_one.slot_changed[0]);
        CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, wants[index], strlen(wants[index]));
    }
}

static void pbd_test_outside_and_hidden(ctest_t *test) {
    const char *inputs[] = {"\u203c", "\u2139", "\U0001d5d5", "\u3299", "\u200d", "\ufe0f", "\U0001f3fd", "\U0001f1fa", "\u200b", "\t"};
    const char *wants[] = {
        "?\n(This page cannot show sign no. 1: U+203C.)",
        "?\n(This page cannot show sign no. 1: U+2139.)",
        "?\n(This page cannot show sign no. 1: U+1D5D5.)",
        "?\n(This page cannot show sign no. 1: U+3299.)",
        "\n(This page cannot show sign no. 1: hidden sign U+200D.)",
        "\n(This page cannot show sign no. 1: hidden sign U+FE0F.)",
        "?\n(This page cannot show sign no. 1: U+1F3FD.)",
        "?\n(This page cannot show sign no. 1: U+1F1FA.)",
        "\n(This page cannot show sign no. 1: hidden sign U+200B.)",
        " \n(This page cannot show sign no. 1: hidden sign U+0009.)",
    };
    for (size_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        pbd_setup(true, 1);
        pbd_set_one(inputs[index], "");
        CHECK(test, pbd_run());
        CHECK(test, pbd_one.slot_changed[0]);
        CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, wants[index], strlen(wants[index]));
    }
}

static void pbd_test_range_edges_on_page(ctest_t *test) {
    const char *inputs[] = {"\u218f", "\u2190", "\u2bff", "\u2c00", "\U0001efff", "\U0001f000", "\U0001faff", "\U0001fb00"};
    const bool kept[] = {false, true, false, false, false, false, false, false};
    for (size_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        pbd_setup(true, 1);
        pbd_set_one(inputs[index], "");
        CHECK(test, pbd_run());
        CHECK_EQ_U64(test, pbd_one.slot_changed[0] ? 1 : 0, kept[index] ? 0 : 1);
        if (kept[index]) CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, inputs[index], strlen(inputs[index]));
    }
}

static void pbd_test_places_across_blocks_and_reset(ctest_t *test) {
    pbd_setup(true, 2);
    pbd_repeat(pbd_input_one, "\U0001f346", 40, &pbd_one.data[0].body);
    pbd_repeat(pbd_input_two, "\U0001f346", 30, &pbd_one.data[0].note);
    pbd_repeat(pbd_input_three, "\U0001f346", 30, &pbd_one.data[1].body);
    pbd_repeat(pbd_input_four, "\U0001f346", 0, &pbd_one.data[1].note);
    CHECK(test, pbd_run());
    CHECK(test, !pbd_one.slot_changed[0]);
    CHECK(test, !pbd_one.slot_changed[1]);
    pbd_setup(true, 2);
    pbd_repeat(pbd_input_four, "\U0001f346", 1, &pbd_one.data[1].note);
    CHECK(test, pbd_run());
    CHECK(test, !pbd_one.slot_changed[0]);
    CHECK(test, pbd_one.slot_changed[1]);
    const char *want = "?\n(This page cannot show sign no. 1: U+1F346, no room left.)";
    CHECK_EQ_MEM(test, pbd_one.got_note[1].ptr, pbd_one.got_note[1].len, want, strlen(want));
    pbd_setup(true, 1);
    pbd_repeat(pbd_input_one, "\U0001f346", 100, &pbd_one.data[0].body);
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pbd_run());
    CHECK(test, !pbd_one.slot_changed[0]);
}

static void pbd_test_numbers_and_five_or_six(ctest_t *test) {
    pbd_setup(true, 1);
    pbd_set_one("\u041f\u0440e\u0302\r\n\U0001f44f\U0001f3fd\u203c", "");
    const char *want_num =
        "\u041f\u0440e\u0302\n\U0001f44f\U0001f3fd?\n(This page cannot show sign no. 5: U+203C.)";
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0]);
    CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, want_num, strlen(want_num));
    pbd_setup(true, 1);
    pbd_set_one("\u203c\u203c\u203c\u203c\u203c", "");
    const char *want_five =
        "?????\n(This page cannot show sign no. 1: U+203C; sign no. 2: U+203C; "
        "sign no. 3: U+203C; sign no. 4: U+203C; sign no. 5: U+203C.)";
    CHECK(test, pbd_run());
    CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, want_five, strlen(want_five));
    pbd_setup(true, 1);
    pbd_set_one("\u203c\u203c\u203c\u203c\u203c\u203c", "");
    const char *want_six =
        "??????\n(This page cannot show sign no. 1: U+203C; sign no. 2: U+203C; "
        "sign no. 3: U+203C; sign no. 4: U+203C; sign no. 5: U+203C; and 1 more.)";
    CHECK(test, pbd_run());
    CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, want_six, strlen(want_six));
}

static void pbd_test_empty_and_unreadable(ctest_t *test) {
    pbd_setup(true, 1);
    pbd_set_one("", "");
    CHECK(test, pbd_run());
    CHECK(test, !pbd_one.slot_changed[0] && !pbd_one.slot_cut[0]);
    CHECK_EQ_U64(test, pbd_one.got_body[0].len, 0);
    pbd_setup(true, 1);
    pbd_one.data[0].body = (core_str_t){.ptr = "\xff", .len = 1};
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0]);
    CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, "(not readable)", strlen("(not readable)"));
}

static void pbd_test_full_emoji(ctest_t *test) {
    pbd_setup(true, 1);
    pbd_repeat(pbd_input_one, "\U0001f346", 2048, &pbd_one.data[0].body);
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0] && !pbd_one.slot_cut[0]);
    CHECK(test, pbd_one.got_body[0].len <= PAGEBLOCKS_WHOLE_BYTES);
    CHECK(test, strstr(pbd_one.got_body[0].ptr, "; and 1943 more.)") != NULL);
}

static void pbd_test_exact_size_and_one_over(ctest_t *test) {
    const char *sentence =
        "\n(This page cannot show sign no. 101: U+1F346, no room left; "
        "sign no. 102: U+1F346, no room left; sign no. 103: U+1F346, no room left; "
        "sign no. 104: U+1F346, no room left; sign no. 105: U+1F346, no room left; and 1 more.)";
    size_t body_emoji = 100 * 4 + 6;
    size_t pad_fit = PAGEBLOCKS_WHOLE_BYTES - strlen(sentence) - body_emoji;
    pbd_setup(true, 1);
    pbd_repeat(pbd_input_one, "\U0001f346", 106, &pbd_one.data[0].body);
    memset(pbd_input_one + 106 * 4, 'a', pad_fit);
    pbd_one.data[0].body.len = 106 * 4 + pad_fit;
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0] && !pbd_one.slot_cut[0]);
    CHECK_EQ_U64(test, pbd_one.got_body[0].len, 8192);
    CHECK(test, strstr(pbd_one.got_body[0].ptr, sentence) != NULL);
    pbd_setup(true, 1);
    pbd_input_one[106 * 4 + pad_fit] = 'a';
    pbd_one.data[0].body.len = 106 * 4 + pad_fit + 1;
    CHECK(test, pbd_run());
    CHECK(test, pbd_one.slot_changed[0] && pbd_one.slot_cut[0]);
    CHECK(test, pbd_one.got_body[0].len <= 8192);
    CHECK(test, strstr(pbd_one.got_body[0].ptr, pbd_cut_notice) != NULL);
}

static void pbd_test_anew_resets_drawn(ctest_t *test) {
    pbd_setup(true, 1);
    pbd_repeat(pbd_input_one, "\U0001f346", 100, &pbd_one.data[0].body);
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pbd_run());
    uint32_t steps = pbd_one.steps;
    CHECK(test, steps > 2);
    for (uint32_t bump = 1; bump < steps; bump++) {
        pbd_setup(true, 1);
        pbd_one.bump_at = bump;
        CHECK(test, pbd_run());
        CHECK(test, pbd_one.steps > steps && !pbd_one.slot_changed[0]);
        CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, pbd_input_one, 400);
    }
}

static void pbd_test_begin_twice_without_open(ctest_t *test) {
    pbd_setup(true, 1);
    pbd_repeat(pbd_input_one, "\U0001f346", 100, &pbd_one.data[0].body);
    pbd_one.data[0].note = core_str_from_cstr("");
    CHECK(test, pageblocks_open(&pbd_look, pbd_arena, sizeof pbd_arena));
    for (uint32_t round = 0; round < 2; round++) {
        CHECK(test, pbd_run_mode(false));
        CHECK(test, !pbd_one.slot_changed[0]);
        CHECK_EQ_MEM(test, pbd_one.got_body[0].ptr, pbd_one.got_body[0].len, pbd_input_one, 400);
    }
}

static void pbd_test_unknown_bundle_null(ctest_t *test) {
    CHECK(test, drawnsigns_of(core_str_from_cstr("bbbbbbbbbbbb")) == NULL);
    CHECK(test, drawnsigns_of(core_str_from_cstr("")) == NULL);
    CHECK(test, drawnsigns_of(core_str_from_cstr("01e92499b53cx")) == NULL);
}

CTEST_SUITE("pageblocks_drawn",
    {"browser_kept_with_drawn", pbd_test_browser_kept_with_drawn},
    {"browser_between_letters_without_drawn", pbd_test_browser_between_letters_without_drawn},
    {"keycaps_named", pbd_test_keycaps_named},
    {"outside_and_hidden", pbd_test_outside_and_hidden},
    {"range_edges_on_page", pbd_test_range_edges_on_page},
    {"places_across_blocks_and_reset", pbd_test_places_across_blocks_and_reset},
    {"numbers_and_five_or_six", pbd_test_numbers_and_five_or_six},
    {"empty_and_unreadable", pbd_test_empty_and_unreadable},
    {"full_emoji", pbd_test_full_emoji},
    {"exact_size_and_one_over", pbd_test_exact_size_and_one_over},
    {"anew_resets_drawn", pbd_test_anew_resets_drawn},
    {"begin_twice_without_open", pbd_test_begin_twice_without_open},
    {"unknown_bundle_null", pbd_test_unknown_bundle_null}
)

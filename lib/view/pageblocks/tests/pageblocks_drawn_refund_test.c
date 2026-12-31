#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum {
    PBREF_SHAPE = 14,
    PBREF_KEY_ID = 1,
    PBREF_KEY_BODY = 2,
    PBREF_BUF_BYTES = 16384,
    PBREF_ARENA_BYTES = 1048576,
    PBREF_PARSE_BYTES = 262144,
    PBREF_NOW = 1766750400,
    PBREF_MAX_BLOCKS = 2,
    PBREF_WHOLE_LEN = 8192,
    PBREF_ROW_ONE_EMOJI = 30,
    PBREF_ROW_TWO_EMOJI = 20,
    PBREF_EMOJI_BYTES = 4
};

typedef struct pbref_subject {
    core_str_t first;
    core_str_t second;
    uint32_t rows;
    uint8_t reserved[4];
} pbref_subject;

typedef struct pbref_state {
    pbref_subject subjects[PBREF_MAX_BLOCKS];
    uint32_t got_rows[PBREF_MAX_BLOCKS];
    core_str_t got_body[PBREF_MAX_BLOCKS];
    bool slot_changed[PBREF_MAX_BLOCKS];
    bool slot_cut[PBREF_MAX_BLOCKS];
    uint8_t slot_state[PBREF_MAX_BLOCKS];
    uint8_t reserved[2];
    pageblocks_bound bound_one;
    pageblocks_bound bound_two;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    screenframe_letters letters;
} pbref_state;

static pageblocks pbref_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbref_arena[PBREF_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbref_parse[PBREF_PARSE_BYTES];
static char pbref_lines[PAGEBLOCKS_LINES_BYTES];
static char pbref_row_one[PBREF_WHOLE_LEN];
static char pbref_row_two[PBREF_WHOLE_LEN];
static char pbref_second_input[PBREF_BUF_BYTES];
static char pbref_out[PBREF_MAX_BLOCKS][PBREF_BUF_BYTES];
static pbref_state pbref_one;

static const rows_field pbref_columns[2] = {
    {.name = "id", .shape = PBREF_SHAPE, .key = PBREF_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body",
     .shape = PBREF_SHAPE,
     .key = PBREF_KEY_BODY,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Body"},
};
static const rows_table pbref_table = {.columns = pbref_columns, .shape = PBREF_SHAPE, .column_count = 2};
static const pageaddress_row pbref_addresses[] = {{.name = "/", .pattern = "/", .title = "Today", .thing = "today"}};
static const may_area pbref_area_rows[1] = {{.number = 1, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"}};
static const may_areas pbref_areas = {.rows = pbref_area_rows, .count = 1};
static const may_need pbref_need_rows[2] = {
    {.action = "drawn.ref1", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "drawn.ref2", .kind = MAY_BASIC, .rule = MAY_ALL},
};
static const may_need *const pbref_need_parts[] = {pbref_need_rows};
static const size_t pbref_need_counts[] = {2};
static const may_needs pbref_needs = {.parts = pbref_need_parts, .part_counts = pbref_need_counts, .part_count = 1, .areas = &pbref_areas};
static screenblock_need pbref_classes[BLOCKS_CLASS_ROWS];
static const char *const pbref_class_words[BLOCKS_CLASS_ROWS] = {"this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const face_look pbref_face_one = {.read = "drawn.ref1", .thing = &pbref_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_look pbref_face_two = {.read = "drawn.ref2", .thing = &pbref_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const char *const pbref_also[] = {"id"};
static const face_source pbref_src_one[] = {{.name = "notes", .look = &pbref_face_one, .also = pbref_also, .also_count = 1}};
static const face_source pbref_src_two[] = {{.name = "notes", .look = &pbref_face_two, .also = pbref_also, .also_count = 1}};
static const screendoc_read pbref_doc_reads[2] = {
    {.name = "drawn.ref1", .table = &pbref_table, .says = "body"},
    {.name = "drawn.ref2", .table = &pbref_table, .says = "body"},
};
static const screendoc_rules pbref_docs = {.reads = pbref_doc_reads, .read_count = 2};
static const pageblocks_words pbref_words[] = {{.name = "Notes", .area = "notes", .calm = "None.", .one = "note", .many = "notes"}};
static const char pbref_doc_one[] =
    "{\"surfaceId\":\"ref1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"drawn.ref1\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}";
static const char pbref_doc_two[] =
    "{\"surfaceId\":\"ref2\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"drawn.ref2\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}";
static const screenblock_drawn pbref_drawn_one = {.name = "ref1", .document = pbref_doc_one, .sources = pbref_src_one, .number = 1, .source_count = 1};
static const screenblock_drawn pbref_drawn_two = {.name = "ref2", .document = pbref_doc_two, .sources = pbref_src_two, .number = 2, .source_count = 1};
static const pageblocks_part pbref_part_one = {.drawn = &pbref_drawn_one, .words = pbref_words};
static const pageblocks_part pbref_part_two = {.drawn = &pbref_drawn_two, .words = pbref_words};

static void pbref_fill_emoji(char *dest, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        memcpy(dest + (size_t)index * PBREF_EMOJI_BYTES, "\U0001f346", PBREF_EMOJI_BYTES);
    }
}

static void pbref_fill_rows(rows *builder, const void *subject) {
    const pbref_subject *data = subject;
    for (uint32_t index = 0; index < data->rows; index++) {
        rows_begin(builder, PBREF_SHAPE);
        rows_unsigned_data(builder, PBREF_KEY_ID, index + 1);
        rows_text_data(builder, PBREF_KEY_BODY, index == 0 ? data->first : data->second);
    }
}

static bool pbref_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const pbref_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = state->asking.now_s, .person = state->person};
    return true;
}

static pageblocks_found pbref_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pbref_state *state = context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Notes"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &state->bound_one, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("One")};
    plan->blocks[1] = (pageblocks_block){.bound = &state->bound_two, .key = core_str_from_cstr("b2"), .title = core_str_from_cstr("Two")};
    plan->block_count = PBREF_MAX_BLOCKS;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state pbref_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const pbref_state *state = context;
    size_t slot = core_str_eq(core_str_from_cstr(source->look->read), core_str_from_cstr("drawn.ref1")) ? 0 : 1;
    (void)ask;
    rows_reply reply = {.fill = pbref_fill_rows, .subject = &state->subjects[slot], .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static void pbref_init(void) {
    core_arena_t arena;
    if (pbref_one.bound_one.part != NULL) return;
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        pbref_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    pbref_one.letters = screenframe_kit_letters("regular");
    (void)core_arena_init(&arena, pbref_arena, sizeof pbref_arena);
    (void)pageblocks_bind(&pbref_one.bound_one, &pbref_part_one, &pbref_docs, &arena);
    (void)pageblocks_bind(&pbref_one.bound_two, &pbref_part_two, &pbref_docs, &arena);
}

static void pbref_take_block(const json_value_t *model, const char *key, uint32_t slot) {
    const json_value_t *rows = json_obj_get(json_obj_get(json_obj_get(model, core_str_from_cstr(key)), core_str_from_cstr("notes")),
                                            core_str_from_cstr("rows"));
    core_str_t value = {0};
    if (rows == NULL) return;
    pbref_one.got_rows[slot] = (uint32_t)json_len(rows);
    if (json_len(rows) > 0 && json_get_str(json_obj_get(json_at(rows, 0), core_str_from_cstr("body")), &value) && value.len < PBREF_BUF_BYTES) {
        memcpy(pbref_out[slot], value.ptr, value.len);
        pbref_out[slot][value.len] = '\0';
        pbref_one.got_body[slot] = (core_str_t){.ptr = pbref_out[slot], .len = value.len};
    }
}

static void pbref_parse_lines(void) {
    core_str_t rest = core_str_from_cstr(pbref_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        (void)core_arena_init(&arena, pbref_parse, sizeof pbref_parse);
        if (json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) != JSON_OK) continue;
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        if (model == NULL) continue;
        pbref_take_block(model, "b1", 0);
        pbref_take_block(model, "b2", 1);
    }
}

static void pbref_reset_outputs(void) {
    memset(pbref_one.got_rows, 0, sizeof pbref_one.got_rows);
    memset(pbref_one.got_body, 0, sizeof pbref_one.got_body);
    memset(pbref_one.slot_changed, 0, sizeof pbref_one.slot_changed);
    memset(pbref_one.slot_cut, 0, sizeof pbref_one.slot_cut);
    memset(pbref_one.slot_state, 0, sizeof pbref_one.slot_state);
}

static void pbref_prepare_rules(void) {
    pbref_one.person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    pbref_one.asking = (may_asking){.person = &pbref_one.person, .now_s = PBREF_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pbref_one.rules = (pageblocks_rules){
        .addresses = pbref_addresses,
        .address_count = 1,
        .documents = &pbref_docs,
        .needs = &pbref_needs,
        .classes = pbref_classes,
        .class_words = pbref_class_words,
        .letters = &pbref_one.letters,
        .drawn = drawnsigns_of(core_str_from_cstr("2d0e4996941d")),
        .base_offset_s = 7200,
    };
}

static void pbref_prepare(uint32_t second_emoji) {
    size_t row_one_prefix = (size_t)PBREF_ROW_ONE_EMOJI * PBREF_EMOJI_BYTES;
    size_t row_two_prefix = (size_t)PBREF_ROW_TWO_EMOJI * PBREF_EMOJI_BYTES;
    pbref_init();
    pbref_fill_emoji(pbref_row_one, PBREF_ROW_ONE_EMOJI);
    memset(pbref_row_one + row_one_prefix, 'a', PBREF_WHOLE_LEN - row_one_prefix);
    pbref_fill_emoji(pbref_row_two, PBREF_ROW_TWO_EMOJI);
    memset(pbref_row_two + row_two_prefix, 'b', PBREF_WHOLE_LEN - row_two_prefix);
    pbref_fill_emoji(pbref_second_input, second_emoji);
    pbref_one.subjects[0] = (pbref_subject){
        .first = {.ptr = pbref_row_one, .len = PBREF_WHOLE_LEN},
        .second = {.ptr = pbref_row_two, .len = PBREF_WHOLE_LEN},
        .rows = 2,
    };
    pbref_one.subjects[1] = (pbref_subject){
        .first = {.ptr = pbref_second_input, .len = (size_t)second_emoji * PBREF_EMOJI_BYTES},
        .rows = 1,
    };
    pbref_reset_outputs();
    pbref_prepare_rules();
}

static bool pbref_run(uint32_t second_emoji) {
    core_buf_t lines;
    pbref_prepare(second_emoji);
    pageblocks_ask ask = {.asking = &pbref_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBREF_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbref_one, .rules = &pbref_one.rules, .now = pbref_now, .plan = pbref_plan, .read = pbref_read};
    memset(pbref_lines, 0, sizeof pbref_lines);
    if (!core_buf_init(&lines, pbref_lines, sizeof pbref_lines)) return false;
    if (!pageblocks_open(&pbref_look, pbref_arena, sizeof pbref_arena)) return false;
    if (!pageblocks_begin(&pbref_look, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbref_look, &lines);
        if (turn == PAGEBLOCKS_MORE) {
            pbref_one.slot_state[0] = pbref_look.slots[0].state;
            pbref_one.slot_cut[0] = pbref_look.slots[0].cut;
            pbref_one.slot_changed[0] = pbref_look.slots[0].words_changed;
            pbref_one.slot_state[1] = pbref_look.slots[SCREENBLOCK_SOURCES].state;
            pbref_one.slot_cut[1] = pbref_look.slots[SCREENBLOCK_SOURCES].cut;
            pbref_one.slot_changed[1] = pbref_look.slots[SCREENBLOCK_SOURCES].words_changed;
        }
    }
    pbref_parse_lines();
    return turn == PAGEBLOCKS_DONE;
}

static void pbref_test_dropped_row_returns_places(ctest_t *test) {
    CHECK(test, pbref_run(70));
    CHECK_EQ_U64(test, pbref_one.slot_state[0], SCREENFRAME_ROWS);
    CHECK(test, pbref_one.slot_cut[0]);
    CHECK(test, !pbref_one.slot_changed[0]);
    CHECK_EQ_U64(test, pbref_one.got_rows[0], 1);
    CHECK_EQ_U64(test, pbref_one.slot_state[1], SCREENFRAME_ROWS);
    CHECK_EQ_U64(test, pbref_one.got_rows[1], 1);
    CHECK(test, !pbref_one.slot_changed[1]);
    CHECK(test, !pbref_one.slot_cut[1]);
    CHECK_EQ_MEM(test, pbref_one.got_body[1].ptr, pbref_one.got_body[1].len, pbref_second_input, 280);
    CHECK(test, pbref_run(71));
    CHECK_EQ_U64(test, pbref_one.slot_state[0], SCREENFRAME_ROWS);
    CHECK(test, pbref_one.slot_cut[0]);
    CHECK_EQ_U64(test, pbref_one.got_rows[0], 1);
    CHECK_EQ_U64(test, pbref_one.slot_state[1], SCREENFRAME_ROWS);
    CHECK_EQ_U64(test, pbref_one.got_rows[1], 1);
    CHECK(test, pbref_one.slot_changed[1]);
    CHECK(test, strstr(pbref_one.got_body[1].ptr, "\n(This page cannot show sign no. 71: U+1F346, no room left.)") != NULL);
}

static void pbref_test_unreadable_returns_places(ctest_t *test) {
    pbref_init();
    pbref_fill_emoji(pbref_row_one, 50);
    pbref_row_one[200] = (char)0xFF;
    pbref_fill_emoji(pbref_second_input, 100);
    pbref_one.subjects[0] = (pbref_subject){.first = {.ptr = pbref_row_one, .len = 201}, .rows = 1};
    pbref_one.subjects[1] = (pbref_subject){.first = {.ptr = pbref_second_input, .len = 400}, .rows = 1};
    pbref_reset_outputs();
    pbref_prepare_rules();
    core_buf_t lines;
    pageblocks_ask ask = {.asking = &pbref_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBREF_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbref_one, .rules = &pbref_one.rules, .now = pbref_now, .plan = pbref_plan, .read = pbref_read};
    memset(pbref_lines, 0, sizeof pbref_lines);
    CHECK(test, core_buf_init(&lines, pbref_lines, sizeof pbref_lines));
    CHECK(test, pageblocks_open(&pbref_look, pbref_arena, sizeof pbref_arena));
    CHECK(test, pageblocks_begin(&pbref_look, &ask, &asks));
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbref_look, &lines);
        if (turn == PAGEBLOCKS_MORE) {
            pbref_one.slot_changed[0] = pbref_look.slots[0].words_changed;
            pbref_one.slot_changed[1] = pbref_look.slots[SCREENBLOCK_SOURCES].words_changed;
        }
    }
    pbref_parse_lines();
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    CHECK(test, pbref_one.slot_changed[0] && !pbref_one.slot_changed[1]);
    CHECK_EQ_MEM(test, pbref_one.got_body[1].ptr, pbref_one.got_body[1].len, pbref_second_input, 400);
}

static const char pbref_compose_font_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":233,\"advances\":[500]},"
    "{\"first\":768,\"advances\":[0,0,0,0,0,0,0,0,0]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":1105,\"advances\":[600]},"
    "{\"first\":1117,\"advances\":[600]},"
    "{\"first\":9633,\"advances\":[600]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[],\"drawnAsNothing\":[[0,31],[127,159],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbref_compose_mem[PBREF_PARSE_BYTES];
static screenframe_signs pbref_compose_signs;
static screenframe_letters pbref_compose_face;

static void pbref_compose_init(void) {
    core_arena_t arena;
    pbref_init();
    if (pbref_compose_signs.face_count != 0) return;
    (void)core_arena_init(&arena, pbref_compose_mem, sizeof pbref_compose_mem);
    (void)screenframe_signs_read(&pbref_compose_signs, core_str_from_cstr(pbref_compose_font_json), &arena);
    pbref_compose_face = (screenframe_letters){
        .signs = &pbref_compose_signs,
        .family = core_str_from_cstr("plain"),
        .weight = core_str_from_cstr("regular"),
        .of_this_page = true,
        .as_they_stand = true,
    };
}

static bool pbref_run_compose(core_str_t input, bool use_drawn, bool *lost) {
    core_buf_t lines;
    pbref_compose_init();
    pbref_one.subjects[0] = (pbref_subject){.first = input, .rows = 1};
    pbref_one.subjects[1] = (pbref_subject){.first = core_str_from_cstr(""), .rows = 0};
    pbref_reset_outputs();
    pbref_prepare_rules();
    pbref_one.rules.letters = &pbref_compose_face;
    pbref_one.rules.drawn = use_drawn ? drawnsigns_of(core_str_from_cstr("2d0e4996941d")) : NULL;
    pageblocks_ask ask = {.asking = &pbref_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBREF_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbref_one, .rules = &pbref_one.rules, .now = pbref_now, .plan = pbref_plan, .read = pbref_read};
    memset(pbref_lines, 0, sizeof pbref_lines);
    if (!core_buf_init(&lines, pbref_lines, sizeof pbref_lines)) return false;
    if (!pageblocks_open(&pbref_look, pbref_arena, sizeof pbref_arena)) return false;
    if (!pageblocks_begin(&pbref_look, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbref_look, &lines);
        if (turn == PAGEBLOCKS_MORE) {
            pbref_one.slot_changed[0] = pbref_look.slots[0].words_changed;
            *lost = pbref_look.signs_lost;
        }
    }
    pbref_parse_lines();
    return turn == PAGEBLOCKS_DONE;
}

static void pbref_test_decomposed_letters(ctest_t *test) {
    bool lost = false;
    const char *input = "\u0438\u0306 \u0418\u0306 \u0438\u0300 \u0435\u0308 e\u0301";
    const char *composed = "\u0439 \u0419 \u045d \u0451 \u00e9";
    const char *stress = "\u0435\u0301";
    const char *stress_want = "\u25a1\n(This page cannot show sign no. 1: U+0435.)";
    CHECK(test, pbref_run_compose(core_str_from_cstr(input), true, &lost));
    CHECK(test, !pbref_one.slot_changed[0]);
    CHECK(test, !lost);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, composed, strlen(composed));
    CHECK(test, pbref_run_compose(core_str_from_cstr(input), false, &lost));
    CHECK(test, !pbref_one.slot_changed[0]);
    CHECK(test, !lost);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, composed, strlen(composed));
    CHECK(test, pbref_run_compose(core_str_from_cstr(stress), true, &lost));
    CHECK(test, pbref_one.slot_changed[0]);
    CHECK(test, lost);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, stress_want, strlen(stress_want));
}

static void pbref_test_two_marks(ctest_t *test) {
    bool lost = false;
    const char *two_marks = "\u0435\u0308\u0301";
    const char *drawn_miss = "\u25a1\n(This page cannot show sign no. 1: U+0435.)";
    const char *plain_miss = "\u0435\u25a1\n(This text holds signs that this page cannot show.)";
    CHECK(test, pbref_run_compose(core_str_from_cstr(two_marks), true, &lost));
    CHECK(test, pbref_one.slot_changed[0]);
    CHECK(test, lost);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, drawn_miss, strlen(drawn_miss));
    CHECK(test, pbref_run_compose(core_str_from_cstr(two_marks), false, &lost));
    CHECK(test, pbref_one.slot_changed[0]);
    CHECK(test, lost);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, plain_miss, strlen(plain_miss));
}

static void pbref_test_no_letters_no_compose(ctest_t *test) {
    core_buf_t lines;
    core_str_t input = core_str_from_cstr("\u0438\u0306");
    pbref_compose_init();
    pbref_one.subjects[0] = (pbref_subject){.first = input, .rows = 1};
    pbref_one.subjects[1] = (pbref_subject){.first = core_str_from_cstr(""), .rows = 0};
    pbref_reset_outputs();
    pbref_prepare_rules();
    pbref_one.rules.letters = NULL;
    pbref_one.rules.drawn = NULL;
    pageblocks_ask ask = {.asking = &pbref_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBREF_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbref_one, .rules = &pbref_one.rules, .now = pbref_now, .plan = pbref_plan, .read = pbref_read};
    memset(pbref_lines, 0, sizeof pbref_lines);
    CHECK(test, core_buf_init(&lines, pbref_lines, sizeof pbref_lines));
    CHECK(test, pageblocks_open(&pbref_look, pbref_arena, sizeof pbref_arena));
    CHECK(test, pageblocks_begin(&pbref_look, &ask, &asks));
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbref_look, &lines);
        if (turn == PAGEBLOCKS_MORE) pbref_one.slot_changed[0] = pbref_look.slots[0].words_changed;
    }
    pbref_parse_lines();
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    CHECK(test, !pbref_one.slot_changed[0]);
    CHECK_EQ_MEM(test, pbref_one.got_body[0].ptr, pbref_one.got_body[0].len, input.ptr, input.len);
}

CTEST_SUITE(
    "pageblocks_drawn_refund",
    {"dropped_row_returns_places", pbref_test_dropped_row_returns_places},
    {"unreadable_returns_places", pbref_test_unreadable_returns_places},
    {"decomposed_letters", pbref_test_decomposed_letters},
    {"two_marks", pbref_test_two_marks},
    {"no_letters_no_compose", pbref_test_no_letters_no_compose}
)

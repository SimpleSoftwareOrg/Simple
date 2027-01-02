#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum {
    PBCUT_SHAPE = 13,
    PBCUT_KEY_ID = 1,
    PBCUT_KEY_BODY = 2,
    PBCUT_BUF_BYTES = 16384,
    PBCUT_ARENA_BYTES = 1048576,
    PBCUT_PARSE_BYTES = 262144,
    PBCUT_NOW = 1766750400,
    PBCUT_CUT_BYTES = 53,
    PBCUT_ROOM = 8139
};

static const char pbcut_notice[] = "\n(The text goes on. This page cannot show all of it.)";

typedef struct pbcut_state {
    core_str_t body;
    core_str_t got_body;
    bool slot_changed;
    bool slot_cut;
    uint8_t reserved[6];
    pageblocks_bound bound;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    screenframe_letters letters;
} pbcut_state;

static pageblocks pbcut_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbcut_arena[PBCUT_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char pbcut_parse[PBCUT_PARSE_BYTES];
static char pbcut_lines[PAGEBLOCKS_LINES_BYTES];
static char pbcut_input[PBCUT_BUF_BYTES];
static char pbcut_expected[PBCUT_BUF_BYTES];
static char pbcut_out[PBCUT_BUF_BYTES];
static pbcut_state pbcut_one;

static const rows_field pbcut_columns[2] = {
    {.name = "id", .shape = PBCUT_SHAPE, .key = PBCUT_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body",
     .shape = PBCUT_SHAPE,
     .key = PBCUT_KEY_BODY,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Body"},
};
static const rows_table pbcut_table = {.columns = pbcut_columns, .shape = PBCUT_SHAPE, .column_count = 2};
static const pageaddress_row pbcut_addresses[] = {{.name = "/", .pattern = "/", .title = "Today", .thing = "today"}};
static const may_area pbcut_area_rows[1] = {{.number = 1, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"}};
static const may_areas pbcut_areas = {.rows = pbcut_area_rows, .count = 1};
static const may_need pbcut_need_rows[1] = {{.action = "drawn.cut", .kind = MAY_BASIC, .rule = MAY_ALL}};
static const may_need *const pbcut_need_parts[] = {pbcut_need_rows};
static const size_t pbcut_need_counts[] = {1};
static const may_needs pbcut_needs = {.parts = pbcut_need_parts, .part_counts = pbcut_need_counts, .part_count = 1, .areas = &pbcut_areas};
static screenblock_need pbcut_classes[BLOCKS_CLASS_ROWS];
static const char *const pbcut_class_words[BLOCKS_CLASS_ROWS] = {"this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const face_look pbcut_face = {.read = "drawn.cut", .thing = &pbcut_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const char *const pbcut_also[] = {"id"};
static const face_source pbcut_sources[] = {{.name = "notes", .look = &pbcut_face, .also = pbcut_also, .also_count = 1}};
static const screendoc_read pbcut_doc_reads[1] = {{.name = "drawn.cut", .table = &pbcut_table, .says = "body"}};
static const screendoc_rules pbcut_docs = {.reads = pbcut_doc_reads, .read_count = 1};
static const pageblocks_words pbcut_words[] = {{.name = "Notes", .area = "notes", .calm = "None.", .one = "note", .many = "notes"}};
static const char pbcut_doc[] =
    "{\"surfaceId\":\"one\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"drawn.cut\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}";
static const screenblock_drawn pbcut_drawn = {.name = "one", .document = pbcut_doc, .sources = pbcut_sources, .number = 1, .source_count = 1};
static const pageblocks_part pbcut_part = {.drawn = &pbcut_drawn, .words = pbcut_words};

static void pbcut_fill(rows *builder, const void *subject) {
    const core_str_t *body = subject;
    rows_begin(builder, PBCUT_SHAPE);
    rows_unsigned_data(builder, PBCUT_KEY_ID, 1);
    rows_text_data(builder, PBCUT_KEY_BODY, *body);
}

static bool pbcut_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const pbcut_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = state->asking.now_s, .person = state->person};
    return true;
}

static pageblocks_found pbcut_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pbcut_state *state = context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Notes"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &state->bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("One")};
    plan->block_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state pbcut_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const pbcut_state *state = context;
    (void)ask;
    rows_reply reply = {.fill = pbcut_fill, .subject = &state->body, .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static void pbcut_init(void) {
    core_arena_t arena;
    if (pbcut_one.bound.part != NULL) return;
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        pbcut_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    pbcut_one.letters = screenframe_kit_letters("regular");
    (void)core_arena_init(&arena, pbcut_arena, sizeof pbcut_arena);
    (void)pageblocks_bind(&pbcut_one.bound, &pbcut_part, &pbcut_docs, &arena);
}

static void pbcut_parse_lines(void) {
    core_str_t rest = core_str_from_cstr(pbcut_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        (void)core_arena_init(&arena, pbcut_parse, sizeof pbcut_parse);
        if (json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) != JSON_OK) continue;
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        const json_value_t *rows = json_obj_get(json_obj_get(json_obj_get(model, core_str_from_cstr("b1")), core_str_from_cstr("notes")),
                                                core_str_from_cstr("rows"));
        core_str_t value = {0};
        if (rows != NULL && json_len(rows) > 0 && json_get_str(json_obj_get(json_at(rows, 0), core_str_from_cstr("body")), &value) &&
            value.len < PBCUT_BUF_BYTES) {
            memcpy(pbcut_out, value.ptr, value.len);
            pbcut_out[value.len] = '\0';
            pbcut_one.got_body = (core_str_t){.ptr = pbcut_out, .len = value.len};
        }
    }
}

static void pbcut_prepare(size_t prefix_len, const char *sign, size_t sign_len) {
    pbcut_init();
    memset(pbcut_input, 'a', prefix_len);
    memcpy(pbcut_input + prefix_len, sign, sign_len);
    memset(pbcut_input + prefix_len + sign_len, 'b', 80);
    pbcut_one.body = (core_str_t){.ptr = pbcut_input, .len = prefix_len + sign_len + 80};
    pbcut_one.got_body = (core_str_t){0};
    pbcut_one.slot_changed = false;
    pbcut_one.slot_cut = false;
    pbcut_one.person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    pbcut_one.asking = (may_asking){.person = &pbcut_one.person, .now_s = PBCUT_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pbcut_one.rules = (pageblocks_rules){
        .addresses = pbcut_addresses,
        .address_count = 1,
        .documents = &pbcut_docs,
        .needs = &pbcut_needs,
        .classes = pbcut_classes,
        .class_words = pbcut_class_words,
        .letters = &pbcut_one.letters,
        .drawn = drawnsigns_of(core_str_from_cstr("542d5c7fcc2a")),
        .base_offset_s = 7200,
    };
}

static const pageblocks_asks_ops pbcut_asks_ops = {.now = pbcut_now, .plan = pbcut_plan, .read = pbcut_read};

static bool pbcut_run(size_t prefix_len, const char *sign, size_t sign_len) {
    core_buf_t lines;
    pbcut_prepare(prefix_len, sign, sign_len);
    pageblocks_ask ask = {.asking = &pbcut_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBCUT_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbcut_one, .ops = &pbcut_asks_ops, .rules = &pbcut_one.rules};
    memset(pbcut_lines, 0, sizeof pbcut_lines);
    if (!core_buf_init(&lines, pbcut_lines, sizeof pbcut_lines)) return false;
    if (!pageblocks_open(&pbcut_look, pbcut_arena, sizeof pbcut_arena)) return false;
    if (!pageblocks_begin(&pbcut_look, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbcut_look, &lines);
        if (turn == PAGEBLOCKS_MORE) {
            pbcut_one.slot_changed = pbcut_look.slots[0].words_changed;
            pbcut_one.slot_cut = pbcut_look.slots[0].words_cut;
        }
    }
    pbcut_parse_lines();
    return turn == PAGEBLOCKS_DONE;
}

static size_t pbcut_expect(size_t prefix_len, const char *sign, size_t sign_len, bool keep_sign) {
    size_t kept = prefix_len;
    memset(pbcut_expected, 'a', prefix_len);
    if (keep_sign) {
        memcpy(pbcut_expected + kept, sign, sign_len);
        kept += sign_len;
    }
    memcpy(pbcut_expected + kept, pbcut_notice, PBCUT_CUT_BYTES);
    return kept + PBCUT_CUT_BYTES;
}

static void pbcut_check_edges(ctest_t *test, const char *sign, size_t sign_len, size_t inside_bytes) {
    size_t exact = PBCUT_ROOM - sign_len;
    size_t one_short = exact + 1;
    size_t inside = PBCUT_ROOM - inside_bytes;
    size_t want_len = pbcut_expect(exact, sign, sign_len, true);
    CHECK(test, pbcut_run(exact, sign, sign_len));
    CHECK(test, pbcut_one.slot_cut && !pbcut_one.slot_changed);
    CHECK_EQ_MEM(test, pbcut_one.got_body.ptr, pbcut_one.got_body.len, pbcut_expected, want_len);
    want_len = pbcut_expect(one_short, sign, sign_len, false);
    CHECK(test, pbcut_run(one_short, sign, sign_len));
    CHECK(test, pbcut_one.slot_cut && !pbcut_one.slot_changed);
    CHECK_EQ_MEM(test, pbcut_one.got_body.ptr, pbcut_one.got_body.len, pbcut_expected, want_len);
    want_len = pbcut_expect(inside, sign, sign_len, false);
    CHECK(test, pbcut_run(inside, sign, sign_len));
    CHECK(test, pbcut_one.slot_cut && !pbcut_one.slot_changed);
    CHECK_EQ_MEM(test, pbcut_one.got_body.ptr, pbcut_one.got_body.len, pbcut_expected, want_len);
}

static void pbcut_test_family_with_two_joiners(ctest_t *test) {
    const char family[] = "\U0001f468\u200d\U0001f469\u200d\U0001f467";
    CHECK_EQ_U64(test, sizeof family - 1, 18);
    pbcut_check_edges(test, family, 18, 7);
}

static void pbcut_test_flag_pair(ctest_t *test) {
    const char flag[] = "\U0001f1fa\U0001f1f8";
    CHECK_EQ_U64(test, sizeof flag - 1, 8);
    pbcut_check_edges(test, flag, 8, 4);
}

static void pbcut_test_skin_tone(ctest_t *test) {
    const char clap[] = "\U0001f44f\U0001f3fd";
    CHECK_EQ_U64(test, sizeof clap - 1, 8);
    pbcut_check_edges(test, clap, 8, 4);
}

static const screenframe_letters *pbcut_keep_letters(const screenframe_letters *letters) {
    static screenframe_letters saved;
    if (letters == NULL) return NULL;
    saved = *letters;
    return &saved;
}

static void pbcut_prepare_text(core_str_t body, const screenframe_letters *letters) {
    pbcut_init();
    pbcut_one.body = body;
    pbcut_one.got_body = (core_str_t){0};
    pbcut_one.slot_changed = false;
    pbcut_one.slot_cut = false;
    pbcut_one.person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    pbcut_one.asking = (may_asking){.person = &pbcut_one.person, .now_s = PBCUT_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pbcut_one.rules = (pageblocks_rules){
        .addresses = pbcut_addresses,
        .address_count = 1,
        .documents = &pbcut_docs,
        .needs = &pbcut_needs,
        .classes = pbcut_classes,
        .class_words = pbcut_class_words,
        .letters = pbcut_keep_letters(letters),
        .drawn = drawnsigns_of(core_str_from_cstr("542d5c7fcc2a")),
        .base_offset_s = 7200,
    };
}

static bool pbcut_run_text(core_str_t body, const screenframe_letters *letters, bool *signs_lost) {
    core_buf_t lines;
    pbcut_prepare_text(body, letters);
    pageblocks_ask ask = {.asking = &pbcut_one.asking, .address = core_str_from_cstr("/"), .now_utc = PBCUT_NOW, .wide = 900};
    pageblocks_asks asks = {.context = &pbcut_one, .ops = &pbcut_asks_ops, .rules = &pbcut_one.rules};
    memset(pbcut_lines, 0, sizeof pbcut_lines);
    if (!core_buf_init(&lines, pbcut_lines, sizeof pbcut_lines)) return false;
    if (!pageblocks_open(&pbcut_look, pbcut_arena, sizeof pbcut_arena)) return false;
    if (!pageblocks_begin(&pbcut_look, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&pbcut_look, &lines);
        if (turn == PAGEBLOCKS_MORE) {
            pbcut_one.slot_changed = pbcut_look.slots[0].words_changed;
            pbcut_one.slot_cut = pbcut_look.slots[0].words_cut;
            *signs_lost = pbcut_look.signs_lost;
        }
    }
    pbcut_parse_lines();
    return turn == PAGEBLOCKS_DONE;
}

static void pbcut_test_signs_lost_box_and_ordinary(ctest_t *test) {
    bool lost = false;
    CHECK(test, pbcut_run_text(core_str_from_cstr("hello \U0001f346"), &pbcut_one.letters, &lost));
    CHECK(test, !lost && !pbcut_one.slot_changed);
    CHECK(test, strstr(pbcut_lines, "Some signs cannot be shown here.") == NULL);
    CHECK(test, pbcut_run_text(core_str_from_cstr("bad \u203c"), &pbcut_one.letters, &lost));
    CHECK(test, lost && pbcut_one.slot_changed);
    CHECK(test, strstr(pbcut_lines, "Some signs cannot be shown here.") != NULL);
}

static void pbcut_test_signs_lost_no_room(ctest_t *test) {
    bool lost = false;
    for (size_t index = 0; index < 101; index++) memcpy(pbcut_input + index * 4, "\U0001f346", 4);
    CHECK(test, pbcut_run_text((core_str_t){.ptr = pbcut_input, .len = 404}, &pbcut_one.letters, &lost));
    CHECK(test, lost && pbcut_one.slot_changed);
    CHECK(test, strstr(pbcut_lines, "no room left") != NULL);
    CHECK(test, strstr(pbcut_lines, "Some signs cannot be shown here.") != NULL);
}

static void pbcut_test_without_letters_all_missed(ctest_t *test) {
    bool lost = false;
    for (size_t index = 0; index < 150; index++) memcpy(pbcut_input + index * 4, "\U0001f346", 4);
    CHECK(test, pbcut_run_text((core_str_t){.ptr = pbcut_input, .len = 600}, NULL, &lost));
    CHECK(test, lost && pbcut_one.slot_changed);
    CHECK(test, strstr(pbcut_lines, "; and 145 more.)") != NULL);
    screenframe_letters unknown = pbcut_one.letters;
    unknown.family = core_str_from_cstr("nobody");
    CHECK(test, pbcut_run_text((core_str_t){.ptr = pbcut_input, .len = 600}, &unknown, &lost));
    CHECK(test, lost && pbcut_one.slot_changed);
    CHECK(test, strstr(pbcut_lines, "; and 145 more.)") != NULL);
}

CTEST_SUITE(
    "pageblocks_drawn_cut",
    {"family_with_two_joiners", pbcut_test_family_with_two_joiners},
    {"flag_pair", pbcut_test_flag_pair},
    {"skin_tone", pbcut_test_skin_tone},
    {"signs_lost_box_and_ordinary", pbcut_test_signs_lost_box_and_ordinary},
    {"signs_lost_no_room", pbcut_test_signs_lost_no_room},
    {"without_letters_all_missed", pbcut_test_without_letters_all_missed}
)

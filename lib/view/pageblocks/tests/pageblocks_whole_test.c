#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { WT_SHAPE = 10, WT_KEY_ID = 1, WT_KEY_BODY = 2, WT_KEY_NOTE = 3, WT_BUF_BYTES = 16384, WT_ARENA_BYTES = 1048576 };
enum { WT_READ_ARENA = 262144, WT_NOW = 1766750400, WT_MAX_ROWS = 4 };

static const char wt_changed[] = "\n(This text holds signs that this page cannot show.)";
static const char wt_cut[] = "\n(The text goes on. This page cannot show all of it.)";

typedef struct wt_row {
    uint64_t own;
    core_str_t body;
    core_str_t note;
} wt_row;

typedef struct wt_subject {
    wt_row rows[WT_MAX_ROWS];
    uint32_t row_count;
    uint8_t reserved[4];
} wt_subject;

typedef struct wt_state {
    wt_subject subject;
    pageblocks_bound bound;
    pageblocks_block block;
    pageblocks_ask ask;
    pageblocks_asks asks;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    core_buf_t lines;
    bool words_cut;
    bool words_changed;
    bool slot_cut;
    bool signs_lost;
    uint8_t slot_state;
    uint8_t reserved[3];
    uint32_t steps;
    core_str_t got_body[WT_MAX_ROWS];
    core_str_t got_note[WT_MAX_ROWS];
} wt_state;

static pageblocks wt_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char wt_arena[WT_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char wt_parse_arena[WT_READ_ARENA];
static char wt_lines[PAGEBLOCKS_LINES_BYTES];
static char wt_input[WT_BUF_BYTES];
static char wt_note_input[WT_BUF_BYTES];
static char wt_extracted[WT_MAX_ROWS][WT_BUF_BYTES];
static char wt_extracted_note[WT_MAX_ROWS][WT_BUF_BYTES];
static wt_state wt_one;
static screenframe_signs wt_box_signs;
static screenframe_letters wt_box_letters;

static const rows_field wt_columns_whole[3] = {
    {.name = "id", .shape = WT_SHAPE, .key = WT_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body", .shape = WT_SHAPE, .key = WT_KEY_BODY, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .whole = 1, .label = "Body"},
    {.name = "note", .shape = WT_SHAPE, .key = WT_KEY_NOTE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .whole = 1, .label = "Note"},
};
static const rows_field wt_columns_plain[3] = {
    {.name = "id", .shape = WT_SHAPE, .key = WT_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body", .shape = WT_SHAPE, .key = WT_KEY_BODY, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Body"},
    {.name = "note", .shape = WT_SHAPE, .key = WT_KEY_NOTE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Note"},
};
static const rows_table wt_table_whole = {.columns = wt_columns_whole, .shape = WT_SHAPE, .column_count = 3};
static const rows_table wt_table_plain = {.columns = wt_columns_plain, .shape = WT_SHAPE, .column_count = 3};

static const pageaddress_row wt_addresses[] = {
    {.name = "/", .pattern = "/", .title = "Today", .thing = "today"},
};
static const may_area wt_areas_rows[1] = {{.number = 1, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"}};
static const may_areas wt_areas = {.rows = wt_areas_rows, .count = 1};
static const may_need wt_need_rows[] = {
    {.action = "notes.list", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "notes.plain", .kind = MAY_BASIC, .rule = MAY_ALL},
};
static const may_need *const wt_need_parts[] = {wt_need_rows};
static const size_t wt_need_counts[] = {2};
static const may_needs wt_needs = {.parts = wt_need_parts, .part_counts = wt_need_counts, .part_count = 1, .areas = &wt_areas};
static screenblock_need wt_classes[BLOCKS_CLASS_ROWS];
static const char *const wt_class_words[BLOCKS_CLASS_ROWS] = {"this", "team", "pay", "money", "readers", "addr", "notes", "acct", "keys"};
static const face_look wt_look_whole = {.read = "notes.list", .thing = &wt_table_whole, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_look wt_look_plain = {.read = "notes.plain", .thing = &wt_table_plain, .way = FACE_COLLECT, .class = FACE_QUIET};
static const char *const wt_also_id[] = {"id"};
static const face_source wt_src_whole[] = {{.name = "notes", .look = &wt_look_whole, .also = wt_also_id, .also_count = 1}};
static const face_source wt_src_plain[] = {{.name = "notes", .look = &wt_look_plain, .also = wt_also_id, .also_count = 1}};
static const screendoc_read wt_doc_reads[] = {
    {.name = "notes.list", .table = &wt_table_whole, .says = "body"},
    {.name = "notes.plain", .table = &wt_table_plain, .says = "body"},
};
static const screendoc_rules wt_docs = {.reads = wt_doc_reads, .read_count = 2};
static const pageblocks_words wt_words[] = {{.name = "Notes", .area = "notes", .calm = "None.", .one = "note", .many = "notes"}};
static const char wt_document[] =
    "{\"surfaceId\":\"notes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"notes.list\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\",\"note\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"note\"}}]}";
static const char wt_document_plain[] =
    "{\"surfaceId\":\"notes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"notes.plain\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"body\",\"note\"]},"
    "{\"id\":\"body\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"note\"}}]}";
static const screenblock_drawn wt_drawn_whole = {.name = "notes", .document = wt_document, .sources = wt_src_whole, .number = 1, .source_count = 1};
static const screenblock_drawn wt_drawn_plain = {
    .name = "notes", .document = wt_document_plain, .sources = wt_src_plain, .number = 2, .source_count = 1};
static const pageblocks_part wt_part_whole = {.drawn = &wt_drawn_whole, .words = wt_words};
static const pageblocks_part wt_part_plain = {.drawn = &wt_drawn_plain, .words = wt_words};

static void wt_fill_rows(rows *builder, const void *subject) {
    const wt_subject *data = subject;
    for (uint32_t index = 0; index < data->row_count; index++) {
        rows_begin(builder, WT_SHAPE);
        rows_unsigned_data(builder, WT_KEY_ID, data->rows[index].own);
        rows_text_data(builder, WT_KEY_BODY, data->rows[index].body);
        rows_text_data(builder, WT_KEY_NOTE, data->rows[index].note);
    }
}

static bool wt_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const wt_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = state->asking.now_s, .person = state->person};
    return true;
}

static pageblocks_found wt_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    wt_state *state = context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Notes"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = state->block;
    plan->block_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state wt_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const wt_state *state = context;
    (void)ask;
    rows_reply reply = {.fill = wt_fill_rows, .subject = &state->subject, .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static void wt_init_rules(wt_state *state, const screenframe_letters *letters) {
    static screenframe_letters wt_saved_letters;
    if (letters != NULL) wt_saved_letters = *letters;
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        wt_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    state->rules = (pageblocks_rules){.addresses = wt_addresses,
                                      .address_count = 1,
                                      .documents = &wt_docs,
                                      .needs = &wt_needs,
                                      .classes = wt_classes,
                                      .class_words = wt_class_words,
                                      .letters = letters != NULL ? &wt_saved_letters : NULL,
                                      .base_offset_s = 7200};
}

static wt_state *wt_setup(bool use_whole, const screenframe_letters *letters) {
    wt_state *state = &wt_one;
    core_arena_t arena;
    memset(state, 0, sizeof *state);
    state->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    state->asking = (may_asking){.person = &state->person, .now_s = WT_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    state->ask = (pageblocks_ask){.asking = &state->asking, .address = core_str_from_cstr("/"), .now_utc = WT_NOW, .wide = 900};
    static const pageblocks_asks_ops ops = {.now = wt_now, .plan = wt_plan, .read = wt_read};
    state->asks = (pageblocks_asks){.context = state, .ops = &ops, .rules = &state->rules};
    wt_init_rules(state, letters);
    (void)core_arena_init(&arena, wt_arena, sizeof wt_arena);
    (void)pageblocks_bind(&state->bound, use_whole ? &wt_part_whole : &wt_part_plain, &wt_docs, &arena);
    state->block = (pageblocks_block){.bound = &state->bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Notes")};
    state->subject.row_count = 1;
    state->subject.rows[0].own = 1;
    state->subject.rows[0].note = core_str_from_cstr("ok");
    return state;
}

static bool wt_copy_field(const json_value_t *row, const char *name, char *dest, core_str_t *out) {
    core_str_t val = {0};
    if (!json_get_str(json_obj_get(row, core_str_from_cstr(name)), &val) || val.len >= WT_BUF_BYTES) return false;
    if (val.len > 0) memcpy(dest, val.ptr, val.len);
    dest[val.len] = '\0';
    *out = (core_str_t){.ptr = dest, .len = val.len};
    return true;
}

static bool wt_extract_rows(wt_state *state) {
    core_str_t rest = core_str_from_cstr(wt_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        if (!core_arena_init(&arena, wt_parse_arena, sizeof wt_parse_arena)) return false;
        if (json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        const json_value_t *notes = json_obj_get(json_obj_get(model, core_str_from_cstr("b1")), core_str_from_cstr("notes"));
        const json_value_t *rows = json_obj_get(notes, core_str_from_cstr("rows"));
        if (rows == NULL) continue;
        for (size_t index = 0; index < json_len(rows) && index < WT_MAX_ROWS; index++) {
            const json_value_t *row = json_at(rows, index);
            if (!wt_copy_field(row, "body", wt_extracted[index], &state->got_body[index])) return false;
            if (!wt_copy_field(row, "note", wt_extracted_note[index], &state->got_note[index])) return false;
        }
        return true;
    }
    return false;
}

static pageblocks_turn wt_run(wt_state *state) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    memset(wt_lines, 0, sizeof wt_lines);
    if (!core_buf_init(&state->lines, wt_lines, sizeof wt_lines)) return PAGEBLOCKS_BROKEN;
    if (!pageblocks_open(&wt_look, wt_arena, sizeof wt_arena) || !pageblocks_begin(&wt_look, &state->ask, &state->asks)) return PAGEBLOCKS_BROKEN;
    while (turn == PAGEBLOCKS_MORE && state->steps < BLOCKS_STEPS_MAX) {
        turn = pageblocks_step(&wt_look, &state->lines);
        if (turn == PAGEBLOCKS_MORE) {
            state->words_cut = wt_look.slots[0].words_cut;
            state->words_changed = wt_look.slots[0].words_changed;
            state->slot_cut = wt_look.slots[0].cut;
            state->slot_state = wt_look.slots[0].state;
            state->signs_lost = wt_look.signs_lost;
        }
        state->steps++;
    }
    if (turn == PAGEBLOCKS_DONE && state->slot_state == SCREENFRAME_ROWS) (void)wt_extract_rows(state);
    return turn;
}

static void wt_prepare_box_font(void) {
    static const uint64_t half = 500;
    wt_box_signs = *screenframe_kit_letters("regular").signs;
    uint64_t ascii_start = wt_box_signs.spans[wt_box_signs.faces[0].span_start].start;
    wt_box_signs.widths[ascii_start + ('~' - ' ')] = 0;
    uint32_t last = wt_box_signs.faces[0].span_start + wt_box_signs.faces[0].span_count - 1;
    wt_box_signs.spans[last] = (screenframe_span){.first = 0x25a1, .count = 1, .start = wt_box_signs.spans[last].start};
    wt_box_signs.widths[wt_box_signs.spans[last].start] = half;
    wt_box_letters = screenframe_kit_letters("regular");
    wt_box_letters.signs = &wt_box_signs;
}

static bool wt_valid_utf8(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        size_t step = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

static uint32_t wt_count_sub(core_str_t hay, const char *needle) {
    size_t nlen = strlen(needle);
    uint32_t count = 0;
    if (hay.len < nlen) return 0;
    for (size_t place = 0; place + nlen <= hay.len; place++) {
        if (memcmp(hay.ptr + place, needle, nlen) == 0) count++;
    }
    return count;
}

static core_str_t wt_repeat(char *dest, const char *pat, size_t count) {
    size_t plen = strlen(pat);
    for (size_t index = 0; index < count; index++) memcpy(dest + index * plen, pat, plen);
    dest[count * plen] = '\0';
    return (core_str_t){.ptr = dest, .len = count * plen};
}

static void t_three_lines_keep_two_breaks(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("one\ntwo\nthree");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "one\ntwo\nthree");
    CHECK(test, !state->words_cut && !state->words_changed && !state->signs_lost);
}

static void t_crlf_cr_and_tab_normalization(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("a\r\nb\rc\td");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "a\nb\nc d\n(This text holds signs that this page cannot show.)");
    CHECK(test, !state->words_cut && state->words_changed);
    state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("a\r\nb");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "a\nb");
    CHECK(test, !state->words_cut && !state->words_changed);
}

static void t_exact_lengths_1024_1025_8191_8192_are_whole(ctest_t *test) {
    static const size_t lengths[4] = {1024, 1025, 8191, 8192};
    screenframe_letters letters = screenframe_kit_letters("regular");
    for (size_t index = 0; index < 4; index++) {
        wt_state *state = wt_setup(true, &letters);
        size_t len = lengths[index];
        core_str_t body = wt_repeat(wt_input, "a", len);
        memcpy(wt_input + len - 3, "end", 3);
        state->subject.rows[0].body = body;
        CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, state->got_body[0].len, len);
        CHECK_EQ_MEM(test, state->got_body[0].ptr + len - 3, 3, "end", 3);
        CHECK(test, !state->words_cut && !state->words_changed);
    }
}

static void t_cyrillic_8192_bytes_is_whole(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = wt_repeat(wt_input, "\xd0\x90", 4096);
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, 8192);
    CHECK(test, wt_valid_utf8(state->got_body[0]));
    CHECK_EQ_MEM(test, state->got_body[0].ptr + 8190, 2, "\xd0\x90", 2);
    CHECK(test, !state->words_cut && !state->words_changed);
}

static void t_8193_bytes_is_cut_to_8192(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = wt_repeat(wt_input, "a", 8193);
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, 8192);
    CHECK(test, state->words_cut && !state->words_changed);
    CHECK_EQ_U64(test, wt_count_sub(state->got_body[0], wt_cut), 1);
    CHECK_EQ_U64(test, wt_count_sub(state->got_body[0], wt_changed), 0);
}

static void wt_check_both_order(ctest_t *test, core_str_t body) {
    const char *first = strstr(body.ptr, wt_changed);
    const char *second = strstr(body.ptr, wt_cut);
    CHECK(test, first != NULL && second != NULL && first < second);
}

static void wt_check_border(ctest_t *test, const screenframe_letters *letters, const char *glyph, size_t prefix) {
    size_t glen = strlen(glyph);
    wt_state *state = wt_setup(true, letters);
    (void)wt_repeat(wt_input, "a", prefix);
    memcpy(wt_input + prefix, glyph, glen);
    memset(wt_input + prefix + glen, 'b', 53);
    state->subject.rows[0].body = (core_str_t){.ptr = wt_input, .len = 8193};
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, prefix + 53);
    CHECK(test, wt_valid_utf8(state->got_body[0]) && state->words_cut);
}

static void t_8192_bytes_with_one_tab_has_both_sentences(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    core_str_t body = wt_repeat(wt_input, "a", 8192);
    wt_input[8191] = '\t';
    state->subject.rows[0].body = body;
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, 8192);
    CHECK(test, state->words_cut && state->words_changed);
    wt_check_both_order(test, state->got_body[0]);
    CHECK(test, memchr(state->got_body[0].ptr, '\t', state->got_body[0].len) == NULL);
}

static void t_8192_unknown_one_byte_letters_expand_and_cut(ctest_t *test) {
    wt_prepare_box_font();
    wt_state *state = wt_setup(true, &wt_box_letters);
    state->subject.rows[0].body = wt_repeat(wt_input, "~ ", 4096);
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK(test, state->got_body[0].len <= 8192);
    CHECK(test, state->words_cut && state->words_changed && state->signs_lost);
    CHECK(test, wt_valid_utf8(state->got_body[0]) && strstr(state->got_body[0].ptr, "\u25a1") != NULL);
    wt_check_both_order(test, state->got_body[0]);
}

static void t_utf8_borders_two_three_and_four_bytes(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_check_border(test, &letters, "\xd0\x90", 8138);
    wt_check_border(test, &letters, "\xe2\x80\x93", 8137);
    wt_check_border(test, NULL, "\xf0\x9f\x93\x96", 8136);
}

static void t_hidden_signs_dropped_and_told_once(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("ab\u200bcd");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "abcd\n(This text holds signs that this page cannot show.)");
    CHECK(test, state->words_changed && !state->words_cut && !state->signs_lost);
    state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("a\u200bb\u202cc");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "abc\n(This text holds signs that this page cannot show.)");
    CHECK_EQ_U64(test, wt_count_sub(state->got_body[0], wt_changed), 1);
}

static void t_a_sign_drawn_as_nothing_is_told(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("ab\u2192cd");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "abcd\n(This text holds signs that this page cannot show.)");
    CHECK(test, state->words_changed && !state->words_cut && !state->signs_lost);
}

static void t_hidden_sign_and_8193_bytes_order(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    memcpy(wt_input, "\xe2\x80\x8b", 3);
    memset(wt_input + 3, 'a', 8193);
    state->subject.rows[0].body = (core_str_t){.ptr = wt_input, .len = 8196};
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, 8192);
    CHECK(test, state->words_changed && state->words_cut);
    wt_check_both_order(test, state->got_body[0]);
}

static void t_unknown_letter_becomes_box_and_control_dropped(ctest_t *test) {
    wt_prepare_box_font();
    wt_state *state = wt_setup(true, &wt_box_letters);
    state->subject.rows[0].body = core_str_from_cstr("a~b");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "a\u25a1b\n(This text holds signs that this page cannot show.)");
    CHECK(test, state->words_changed && !state->words_cut && state->signs_lost);
    state = wt_setup(true, &wt_box_letters);
    state->subject.rows[0].body = core_str_from_cstr("a\x01" "b\x7f" "c");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "abc\n(This text holds signs that this page cannot show.)");
    CHECK(test, state->words_changed && !state->words_cut);
}

static void t_broken_utf8_is_not_readable(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.rows[0].body = core_str_from_cstr("bad\xc3");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "(not readable)");
    CHECK(test, state->words_changed && !state->words_cut);
}

static void t_two_whole_columns_two_rows_and_second_read_clears(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(true, &letters);
    state->subject.row_count = 2;
    state->subject.rows[0].own = 1;
    state->subject.rows[0].body = wt_repeat(wt_input, "a", 8193);
    state->subject.rows[0].note = core_str_from_cstr("short\tnote");
    state->subject.rows[1].own = 2;
    state->subject.rows[1].body = core_str_from_cstr("whole");
    state->subject.rows[1].note = wt_repeat(wt_note_input, "b", 1200);
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK(test, state->words_cut && state->words_changed);
    CHECK_EQ_U64(test, state->got_body[0].len, 8192);
    CHECK_EQ_STR(test, state->got_body[1].ptr, "whole");
    CHECK_EQ_STR(test, state->got_note[0].ptr, "short note\n(This text holds signs that this page cannot show.)");
    CHECK_EQ_U64(test, state->got_note[1].len, 1200);
    state->subject.row_count = 1;
    state->subject.rows[0].body = core_str_from_cstr("clean");
    state->subject.rows[0].note = core_str_from_cstr("ok");
    state->steps = 0;
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK(test, !state->words_cut && !state->words_changed);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "clean");
}

static void t_plain_column_unchanged_without_whole(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    wt_state *state = wt_setup(false, &letters);
    state->subject.rows[0].body = core_str_from_cstr("one\ntwo\u200bthree");
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, state->got_body[0].ptr, "one twothree");
    CHECK(test, !state->words_cut && !state->words_changed);
    state = wt_setup(false, &letters);
    state->subject.rows[0].body = wt_repeat(wt_input, "a", 1200);
    CHECK_EQ_U64(test, wt_run(state), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, state->got_body[0].len, 1021);
    CHECK_EQ_MEM(test, state->got_body[0].ptr + 1020, 1, "?", 1);
    CHECK(test, !state->words_cut && !state->words_changed);
}

CTEST_SUITE("pageblocks_whole", {"three_lines_keep_two_breaks", t_three_lines_keep_two_breaks},
            {"crlf_cr_and_tab_normalization", t_crlf_cr_and_tab_normalization},
            {"exact_lengths_1024_1025_8191_8192_are_whole", t_exact_lengths_1024_1025_8191_8192_are_whole},
            {"cyrillic_8192_bytes_is_whole", t_cyrillic_8192_bytes_is_whole},
            {"8193_bytes_is_cut_to_8192", t_8193_bytes_is_cut_to_8192},
            {"8192_bytes_with_one_tab_has_both_sentences", t_8192_bytes_with_one_tab_has_both_sentences},
            {"8192_unknown_one_byte_letters_expand_and_cut", t_8192_unknown_one_byte_letters_expand_and_cut},
            {"utf8_borders_two_three_and_four_bytes", t_utf8_borders_two_three_and_four_bytes},
            {"hidden_signs_dropped_and_told_once", t_hidden_signs_dropped_and_told_once},
            {"a_sign_drawn_as_nothing_is_told", t_a_sign_drawn_as_nothing_is_told},
            {"hidden_sign_and_8193_bytes_order", t_hidden_sign_and_8193_bytes_order},
            {"unknown_letter_becomes_box_and_control_dropped", t_unknown_letter_becomes_box_and_control_dropped},
            {"broken_utf8_is_not_readable", t_broken_utf8_is_not_readable},
            {"two_whole_columns_two_rows_and_second_read_clears", t_two_whole_columns_two_rows_and_second_read_clears},
            {"plain_column_unchanged_without_whole", t_plain_column_unchanged_without_whole})

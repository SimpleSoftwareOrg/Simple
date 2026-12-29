#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"

#include <string.h>

#include "systems/posting/editorial/posting_view/posting_view_visit.h"

enum { SHEETS_KIT_PERSON = 5, SHEETS_KIT_NOW = 1800000000, KIT_SENTENCE_BYTES = 400 };

static const char *const KIT_LIST_LEFT_OUT[] = {"post", "pub", "leaves_words", "step", "step_kind", "picture", "picture_state", "lang"};
static const char *const KIT_PLANNED_LEFT_OUT[] = {"post", "pub", "leaves_words", "step", "step_kind", "picture", "picture_state", "lang",
                                                   "state", "state_words", "needs"};
static const char *const KIT_NOT_SENT_LEFT_OUT[] = {"post", "pub", "leaves_words", "step_kind", "picture", "picture_state", "lang"};
static const char *const KIT_POST_LEFT_OUT[] = {"open", "post", "pub", "night", "step_kind", "picture", "picture_state", "lang", "can_approve",
                                                "event", "revision", "goes_to", "deed", "deed_words", "written", "hash", "channel_state",
                                                "channel_state_words", "can_delete", "unread"};

const posting_sheets_kit_twin posting_sheets_kit_list_twin = {.left_out = KIT_LIST_LEFT_OUT,
                                                              .left_out_count = sizeof KIT_LIST_LEFT_OUT / sizeof KIT_LIST_LEFT_OUT[0],
                                                              .sheet_shape = POSTING_SHEETS_SHAPE_WAITING,
                                                              .claude_shape = POSTING_COLUMNS_SHAPE_WAITING};
const posting_sheets_kit_twin posting_sheets_kit_planned_twin = {.left_out = KIT_PLANNED_LEFT_OUT,
                                                                 .left_out_count = sizeof KIT_PLANNED_LEFT_OUT / sizeof KIT_PLANNED_LEFT_OUT[0],
                                                                 .sheet_shape = POSTING_SHEETS_SHAPE_PLANNED,
                                                                 .claude_shape = POSTING_COLUMNS_SHAPE_WAITING};
const posting_sheets_kit_twin posting_sheets_kit_not_sent_twin = {.left_out = KIT_NOT_SENT_LEFT_OUT,
                                                                  .left_out_count = sizeof KIT_NOT_SENT_LEFT_OUT / sizeof KIT_NOT_SENT_LEFT_OUT[0],
                                                                  .sheet_shape = POSTING_SHEETS_SHAPE_NOT_SENT,
                                                                  .claude_shape = POSTING_COLUMNS_SHAPE_WAITING};
const posting_sheets_kit_twin posting_sheets_kit_post_twin = {.left_out = KIT_POST_LEFT_OUT,
                                                              .left_out_count = sizeof KIT_POST_LEFT_OUT / sizeof KIT_POST_LEFT_OUT[0],
                                                              .sheet_shape = POSTING_SHEETS_SHAPE_POST,
                                                              .claude_shape = POSTING_COLUMNS_SHAPE_SHOW};

static const posting_ask_access kit_access = {.approvers = {{.person = SHEETS_KIT_PERSON, .enabled = 1u, .used = 1u}},
                                              .editors = {{.person = SHEETS_KIT_PERSON, .role = POSTING_ROLE_EDITOR, .used = 1u}},
                                              .approver_count = 1u,
                                              .editor_count = 1u};
posting_sheets_viewer posting_sheets_kit_viewer = {.access = &kit_access, .person = SHEETS_KIT_PERSON};
static posting_view_scratch kit_scratch;
static char kit_digits[ROWS_DIGITS_BYTES];
static rows_fill_fn kit_post_filled;

static posting_view_facts kit_facts(void) {
    posting_sheets_kit_viewer.posts = posting_view_bench_posts();
    posting_sheets_kit_viewer.goes.content = posting_view_bench_content();
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = SHEETS_KIT_NOW};
}

text_look_out *posting_sheets_kit_look_room(void) {
    return &kit_scratch.look_room;
}

static void fill_list_sheet(rows *builder, const void *subject) {
    posting_sheets_fill_waiting(builder, subject, &posting_sheets_kit_viewer);
}

static void fill_post_sheet(rows *builder, const void *subject) {
    posting_sheets_fill_post(builder, subject, &posting_sheets_kit_viewer, &kit_scratch.look_room);
}

void posting_sheets_kit_write(posting_sheets_kit_pair *pair, const void *source, rows_fill_fn sheet, rows_fill_fn claude) {
    const rows_reply mine = {.fill = sheet, .subject = source};
    const rows_reply theirs = {.fill = claude, .subject = source};
    pair->visits += 1u;
    if (!rows_collect(&theirs, pair->claude, sizeof pair->claude, &pair->claude_bytes)) pair->claude_bytes = 0u;
    if (!rows_collect(&mine, pair->sheet, sizeof pair->sheet, &pair->sheet_bytes)) pair->sheet_bytes = 0u;
}

static void kit_visit_list(const posting_page_wait_source *source, const void *user) {
    posting_sheets_kit_pair *const *pair = user;
    posting_sheets_kit_write(*pair, source, fill_list_sheet, posting_page_fill_wait);
}

static void kit_visit_post(const posting_page_show_source *source, const void *user) {
    posting_sheets_kit_pair *const *pair = user;
    posting_sheets_kit_write(*pair, source, kit_post_filled, posting_page_fill_show);
}

void posting_sheets_kit_list(posting_sheets_kit_pair *pair, const uint8_t *after, uint32_t rows) {
    const posting_view_facts facts = kit_facts();
    const posting_view_waiting_ask ask = {.after = after, .visit = kit_visit_list, .user = &pair, .rows = rows};
    memset(pair, 0, sizeof *pair);
    posting_view_visit_waiting(&facts, &kit_scratch, &ask);
}

bool posting_sheets_kit_post_as(posting_sheets_kit_pair *pair, uint32_t number, rows_fill_fn sheet) {
    const posting_view_facts facts = kit_facts();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_view_show_ask ask = {.post_id = post_id, .visit = kit_visit_post, .user = &pair};
    memset(pair, 0, sizeof *pair);
    posting_view_bench_id(post_id, 0x10u, number);
    kit_post_filled = sheet;
    return posting_view_visit_show(&facts, &kit_scratch, &ask);
}

bool posting_sheets_kit_post(posting_sheets_kit_pair *pair, uint32_t number) {
    return posting_sheets_kit_post_as(pair, number, fill_post_sheet);
}

static const rows_table *kit_table(const posting_sheets_kit_twin *twin, bool is_sheet) {
    if (!is_sheet) return twin->claude_shape == POSTING_COLUMNS_SHAPE_WAITING ? &posting_columns_waiting_table : &posting_columns_show_table;
    if (twin->sheet_shape == POSTING_SHEETS_SHAPE_PLANNED) return &posting_sheets_planned_table;
    if (twin->sheet_shape == POSTING_SHEETS_SHAPE_NOT_SENT) return &posting_sheets_not_sent_table;
    return twin->sheet_shape == POSTING_SHEETS_SHAPE_WAITING ? &posting_sheets_waiting_table : &posting_sheets_post_table;
}

static bool kit_is_left_out(const posting_sheets_kit_twin *twin, const char *name) {
    for (uint32_t index = 0u; index < twin->left_out_count; index++) {
        if (strcmp(twin->left_out[index], name) == 0) return true;
    }
    return false;
}

static bool kit_is_one_word(const char *name, core_str_t said) {
    if (strcmp(name, "state_says") != 0 && strcmp(name, "says") != 0) return false;
    return said.ptr != NULL && memchr(said.ptr, ' ', said.len) == NULL;
}

static bool kit_is_a_sentence(const rows_field *field) {
    static const char *const names[] = {"needs", "step", "state_says", "says"};
    if (field->shape == POSTING_COLUMNS_SHAPE_NOTE && strcmp(field->name, "text") == 0) return true;
    for (uint32_t index = 0u; index < sizeof names / sizeof names[0]; index++) {
        if (strcmp(field->name, names[index]) == 0) return true;
    }
    return false;
}

static void kit_same_sentence(ctest_t *test, core_str_t got, core_str_t want) {
    const bool is_small = want.len > 0u && want.len <= KIT_SENTENCE_BYTES && want.ptr[0] >= 'a' && want.ptr[0] <= 'z';
    CHECK(test, want.len <= KIT_SENTENCE_BYTES && got.len == want.len && got.len > 0u);
    if (got.len != want.len || got.len == 0u) return;
    CHECK_EQ_U64(test, (unsigned char)got.ptr[0], (unsigned char)(is_small ? want.ptr[0] - 'a' + 'A' : want.ptr[0]));
    CHECK_EQ_MEM(test, got.ptr + 1u, got.len - 1u, want.ptr + 1u, want.len - 1u);
}

typedef struct kit_sides {
    rows_data sheet;
    rows_data claude;
    rows_place place[2];
} kit_sides;

static void kit_same_row(ctest_t *test, const kit_sides *sides, const posting_sheets_kit_twin *twin) {
    const rows_data *sheet = &sides->sheet;
    const rows_data *claude = &sides->claude;
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0u; index < claude->table->column_count; index++) {
        const rows_field *field = &claude->table->columns[index];
        const core_str_t name = core_str_from_cstr(field->name);
        core_str_t want;
        core_str_t got;
        if (field->shape != twin->claude_shape) continue;
        want = rows_data_text(claude, sides->place[1], name, digits);
        got = rows_data_text(sheet, sides->place[0], name, kit_digits);
        CHECK_EQ_U64(test, rows_table_column(sheet->table, twin->sheet_shape, name) == NULL, kit_is_left_out(twin, field->name));
        if (kit_is_left_out(twin, field->name)) continue;
        if (kit_is_one_word(field->name, want)) want = (core_str_t){0};
        CHECK_EQ_U64(test, got.ptr == NULL, want.ptr == NULL);
        if (want.ptr == NULL || got.ptr == NULL) continue;
        if (kit_is_a_sentence(field)) kit_same_sentence(test, got, want);
        else CHECK_EQ_MEM(test, got.ptr, got.len, want.ptr, want.len);
    }
}

static bool kit_open(rows_data *data, const posting_sheets_kit_pair *pair, const rows_table *table, bool is_sheet) {
    return is_sheet ? rows_data_open(data, pair->sheet, pair->sheet_bytes, table) : rows_data_open(data, pair->claude, pair->claude_bytes, table);
}

static bool kit_is_skipped(const kit_sides *sides, const char *skipped) {
    char digits[ROWS_DIGITS_BYTES];
    const core_str_t held = rows_data_text(&sides->claude, sides->place[1], core_str_from_cstr("id"), digits);
    return skipped != NULL && core_str_eq(held, core_str_from_cstr(skipped));
}

static bool kit_is_left_away(const kit_sides *sides, const posting_sheets_kit_pair *pair, const char *skipped) {
    static const char label[] = "not sent: ";
    const size_t bytes = sizeof label - 1u;
    char digits[ROWS_DIGITS_BYTES];
    const core_str_t text = rows_data_text(&sides->claude, sides->place[1], core_str_from_cstr("text"), digits);
    core_str_t needs;
    if (kit_is_skipped(sides, skipped)) return true;
    if (skipped == NULL || !kit_is_skipped(sides, "not_sent")) return false;
    needs = posting_sheets_kit_cell(pair, POSTING_SHEETS_SHAPE_POST, 0u, "needs");
    if (text.len != needs.len + bytes || needs.len < 2u || memcmp(text.ptr, label, bytes) != 0) return false;
    return memcmp(text.ptr + bytes + 1u, needs.ptr + 1u, needs.len - 1u) == 0;
}

static bool kit_next_sheet(const rows_data *sheet, rows_place *place) {
    char digits[ROWS_DIGITS_BYTES];
    while (rows_data_next(sheet, place)) {
        if (rows_data_text(sheet, *place, core_str_from_cstr("yes"), digits).ptr == NULL) return true;
    }
    return false;
}

uint32_t posting_sheets_kit_same(ctest_t *test, const posting_sheets_kit_pair *pair, const posting_sheets_kit_twin *twin) {
    rows_table tables[2] = {*kit_table(twin, true), *kit_table(twin, false)};
    kit_sides sides = {0};
    uint32_t count = 0u;
    CHECK(test, kit_open(&sides.sheet, pair, kit_table(twin, true), true));
    CHECK(test, kit_open(&sides.claude, pair, kit_table(twin, false), false));
    tables[0].shape = twin->sheet_shape;
    tables[1].shape = twin->claude_shape;
    sides.sheet.table = &tables[0];
    sides.claude.table = &tables[1];
    while (rows_data_next(&sides.claude, &sides.place[1])) {
        if (kit_is_left_away(&sides, pair, twin->skipped)) continue;
        const bool is_there = kit_next_sheet(&sides.sheet, &sides.place[0]);
        CHECK(test, is_there);
        if (!is_there) return count;
        kit_same_row(test, &sides, twin);
        count += 1u;
    }
    CHECK(test, !kit_next_sheet(&sides.sheet, &sides.place[0]));
    return count;
}

uint32_t posting_sheets_kit_count(const posting_sheets_kit_pair *pair, const rows_table *table, uint16_t shape) {
    rows_table own = *table;
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0u;
    if (!kit_open(&data, pair, table, true)) return UINT32_MAX;
    own.shape = shape;
    data.table = &own;
    while (rows_data_next(&data, &place)) count += 1u;
    return count;
}

core_str_t posting_sheets_kit_cell(const posting_sheets_kit_pair *pair, uint16_t shape, uint32_t row, const char *name) {
    const rows_table *table = shape == POSTING_SHEETS_SHAPE_WAITING ? &posting_sheets_waiting_table : &posting_sheets_post_table;
    rows_table own = *table;
    rows_data data;
    rows_place place = {0};
    if (!kit_open(&data, pair, table, true)) return (core_str_t){NULL, 0u};
    own.shape = shape;
    data.table = &own;
    for (uint32_t index = 0u; index <= row; index++) {
        if (!rows_data_next(&data, &place)) return (core_str_t){NULL, 0u};
    }
    return rows_data_text(&data, place, core_str_from_cstr(name), kit_digits);
}

bool posting_sheets_kit_holds(const unsigned char *bytes, uint32_t used, const char *words) {
    const size_t len = strlen(words);
    for (size_t start = 0u; len > 0u && start + len <= used; start++) {
        if (memcmp(bytes + start, words, len) == 0) return true;
    }
    return false;
}

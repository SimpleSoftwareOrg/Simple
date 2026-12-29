#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"

#include <string.h>

#include "systems/posting/editorial/posting_view/posting_view_visit.h"

enum { SHEETS_KIT_PERSON = 5, SHEETS_KIT_NOW = 1800000000 };

static const posting_sheets_kit_same_cell KIT_LIST_CELLS[] = {{"id", "id"}, {"open", "to_post"}, {"title", "name"}, {"night", "night_day"},
                                                             {"channel", "channel"}, {"state", "state"}, {"leaves", "leaves_at"},
                                                             {"needs", "said"}, {"test", "test"}};
static const posting_sheets_kit_same_cell KIT_POST_CELLS[] = {{"id", "id"}, {"open", "to_post"}, {"title", "name"}, {"day", "night_day"},
                                                             {"channel", "channel"}, {"state", "state"}, {"leaves", "leaves_at"},
                                                             {"needs", "said"}, {"test", "test"}, {"state_says", "says"}, {"text", "text"},
                                                             {"starts", "starts_at"}, {"ends", "ends_at"}, {"button", "button"}};

const posting_sheets_kit_twin posting_sheets_kit_list_twin = {.cells = KIT_LIST_CELLS,
                                                              .cell_count = sizeof KIT_LIST_CELLS / sizeof KIT_LIST_CELLS[0],
                                                              .sheet_shape = POSTING_SHEETS_SHAPE_POST,
                                                              .claude_shape = POSTING_COLUMNS_SHAPE_WAITING};
const posting_sheets_kit_twin posting_sheets_kit_post_twin = {.cells = KIT_POST_CELLS,
                                                              .cell_count = sizeof KIT_POST_CELLS / sizeof KIT_POST_CELLS[0],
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
    posting_sheets_fill_list(builder, subject, &posting_sheets_kit_viewer, POSTING_SHEETS_WAITING);
}

static void fill_post_sheet(rows *builder, const void *subject) {
    posting_sheets_fill_whole(builder, subject, &posting_sheets_kit_viewer, &kit_scratch.look_room);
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

typedef struct kit_sides {
    rows_table tables[2];
    rows_data sheet;
    rows_data claude;
    rows_place place[2];
    char digits[2][ROWS_DIGITS_BYTES];
} kit_sides;

static core_str_t kit_of_sheet(kit_sides *sides, const char *name) {
    return rows_data_text(&sides->sheet, sides->place[0], core_str_from_cstr(name), sides->digits[0]);
}

static core_str_t kit_of_claude(kit_sides *sides, const char *name) {
    return rows_data_text(&sides->claude, sides->place[1], core_str_from_cstr(name), sides->digits[1]);
}

static bool kit_has_no_words(core_str_t cell, const char *name) {
    if (cell.ptr == NULL || cell.len == 0u) return true;
    if (strcmp(name, "button") == 0) return core_str_eq(cell, core_str_from_cstr("none"));
    if (strcmp(name, "state_says") != 0 && strcmp(name, "says") != 0) return false;
    return memchr(cell.ptr, ' ', cell.len) == NULL;
}

static void kit_same_words(ctest_t *test, core_str_t got, core_str_t want) {
    const bool is_small = want.ptr[0] >= 'a' && want.ptr[0] <= 'z' && got.len > 0u && got.ptr[0] != want.ptr[0];
    CHECK_EQ_U64(test, got.len, want.len);
    if (got.len != want.len) return;
    CHECK_EQ_U64(test, (unsigned char)got.ptr[0], (unsigned char)(is_small ? want.ptr[0] - 'a' + 'A' : want.ptr[0]));
    CHECK_EQ_MEM(test, got.ptr + 1u, got.len - 1u, want.ptr + 1u, want.len - 1u);
}

static bool kit_is_told_otherwise(kit_sides *sides, const char *sheet_name) {
    static const posting_sheets_kit_same_cell unsaid[] = {{"said", "unsaid"}, {"says", "says_unsaid"}, {"says", "unsaid"}, {"text", "unsaid"}};
    for (uint32_t index = 0u; index < sizeof unsaid / sizeof unsaid[0]; index++) {
        if (strcmp(unsaid[index].claude, sheet_name) != 0) continue;
        if (rows_table_column(sides->sheet.table, sides->sheet.table->shape, core_str_from_cstr(unsaid[index].sheet)) == NULL) continue;
        if (kit_of_sheet(sides, unsaid[index].sheet).ptr != NULL) return true;
    }
    return false;
}

static bool kit_has_own_name(kit_sides *sides) {
    const core_str_t event = kit_of_sheet(sides, "event");
    return event.ptr == NULL || core_str_eq(event, core_str_from_cstr("named"));
}

static void kit_same_row(ctest_t *test, kit_sides *sides, const posting_sheets_kit_twin *twin) {
    for (uint32_t index = 0u; index < twin->cell_count; index++) {
        const posting_sheets_kit_same_cell cell = twin->cells[index];
        const core_str_t want = kit_of_claude(sides, cell.claude);
        const core_str_t got = kit_of_sheet(sides, cell.sheet);
        const bool is_nothing = kit_has_no_words(want, cell.claude);
        if (strcmp(cell.claude, "title") == 0 && !kit_has_own_name(sides)) continue;
        if (got.ptr == NULL && kit_is_told_otherwise(sides, cell.sheet)) continue;
        CHECK_EQ_U64(test, got.ptr == NULL, is_nothing);
        if (got.ptr != NULL && !is_nothing) kit_same_words(test, got, want);
    }
}

static bool kit_open(rows_data *data, const posting_sheets_kit_pair *pair) {
    return rows_data_open(data, pair->sheet, pair->sheet_bytes, &posting_sheets_whole_table);
}

static bool kit_begin(kit_sides *sides, const posting_sheets_kit_pair *pair, const posting_sheets_kit_twin *twin) {
    const bool is_list = twin->claude_shape == POSTING_COLUMNS_SHAPE_WAITING;
    const rows_table *claude = is_list ? &posting_columns_waiting_table : &posting_columns_show_table;
    memset(sides, 0, sizeof *sides);
    sides->tables[0] = posting_sheets_whole_table;
    sides->tables[1] = *claude;
    sides->tables[0].shape = twin->sheet_shape;
    sides->tables[1].shape = twin->claude_shape;
    if (!kit_open(&sides->sheet, pair) || !rows_data_open(&sides->claude, pair->claude, pair->claude_bytes, claude)) return false;
    sides->sheet.table = &sides->tables[0];
    sides->claude.table = &sides->tables[1];
    return true;
}

uint32_t posting_sheets_kit_same(ctest_t *test, const posting_sheets_kit_pair *pair, const posting_sheets_kit_twin *twin) {
    static kit_sides sides;
    uint32_t count = 0u;
    bool is_there;
    CHECK(test, kit_begin(&sides, pair, twin));
    is_there = rows_data_next(&sides.sheet, &sides.place[0]);
    while (rows_data_next(&sides.claude, &sides.place[1])) {
        const bool is_other = is_there && !core_str_eq(kit_of_sheet(&sides, "id"), kit_of_claude(&sides, "id"));
        if (twin->may_lack_rows && (is_other || !is_there)) continue;
        CHECK(test, is_there);
        if (!is_there) return count;
        kit_same_row(test, &sides, twin);
        count += 1u;
        is_there = rows_data_next(&sides.sheet, &sides.place[0]);
    }
    CHECK(test, !is_there);
    return count;
}

uint32_t posting_sheets_kit_count(const posting_sheets_kit_pair *pair, uint16_t shape) {
    rows_table own = posting_sheets_whole_table;
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0u;
    if (!kit_open(&data, pair)) return UINT32_MAX;
    own.shape = shape;
    data.table = &own;
    while (rows_data_next(&data, &place)) count += 1u;
    return count;
}

core_str_t posting_sheets_kit_cell(const posting_sheets_kit_pair *pair, uint16_t shape, uint32_t row, const char *name) {
    rows_table own = posting_sheets_whole_table;
    rows_data data;
    rows_place place = {0};
    if (!kit_open(&data, pair)) return (core_str_t){NULL, 0u};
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

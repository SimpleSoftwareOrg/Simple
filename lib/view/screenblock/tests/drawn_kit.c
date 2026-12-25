#include "lib/view/screenblock/tests/drawn_kit.h"

static const rows_field kit_columns[] = {
    {.name = "id", .shape = DRAWN_LOANS, .key = DRAWN_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Loan"},
    {.name = "title", .shape = DRAWN_LOANS, .key = DRAWN_KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_STAFF, .label = "Book"},
    {.name = "fee", .shape = DRAWN_LOANS, .key = DRAWN_KEY_FEE, .kind = ROWS_COLUMN_MONEY, .rank = 2, .class = ROWS_CLASS_MONEY, .label = "Fee"},
    {.name = "reader", .shape = DRAWN_LOANS, .key = DRAWN_KEY_READER, .kind = ROWS_COLUMN_WORDS, .rank = 3, .class = ROWS_CLASS_GUEST,
     .label = "Reader"},
};
const rows_table drawn_kit_loans = {.columns = kit_columns, .shape = DRAWN_LOANS, .column_count = 4};
static const rows_field kit_joined_columns[] = {
    {.name = "id", .shape = DRAWN_JOINED, .key = DRAWN_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Thing"},
    {.name = "title", .shape = DRAWN_JOINED, .key = DRAWN_KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "What"},
};
const rows_table drawn_kit_joined = {.columns = kit_joined_columns, .shape = DRAWN_JOINED, .column_count = 2};

static const face_look kit_looks[] = {
    {.read = "library.loans", .thing = &drawn_kit_loans, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "library.returns", .thing = &drawn_kit_loans, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "library.wishes", .thing = &drawn_kit_loans, .way = FACE_COLLECT, .class = FACE_QUIET},
};
static const screendoc_read kit_reads[] = {{.name = "library.loans", .table = &drawn_kit_loans}, {.name = "library.returns", .table = &drawn_kit_loans}};

static drawn_kit kit_place;
static screendoc kit_doc;

screenblock_need drawn_kit_area(uint16_t area, uint8_t level) {
    return (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL, .term_count = 1, .terms = {{.area = area, .level = level}}};
}

screenblock_need drawn_kit_two(uint8_t rule, screenblock_term first, screenblock_term second) {
    return (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = rule, .term_count = 2, .terms = {first, second}};
}

static void kit_rights(drawn_kit *kit) {
    const screenblock_need basic = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) kit->classes[index] = basic;
    kit->classes[ROWS_CLASS_MONEY - 1] = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_SEE);
    kit->classes[ROWS_CLASS_GUEST - 1] = drawn_kit_area(DRAWN_READERS, SCREENBLOCK_SEE);
    kit->reads[0] = (screenblock_read_need){.read = "library.loans", .need = basic};
    kit->reads[1] = (screenblock_read_need){.read = "library.returns", .need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_SEE)};
    kit->reads[2] = (screenblock_read_need){.read = "library.wishes", .need = basic};
    kit->rights = (screenblock_rights){.reads = kit->reads, .classes = kit->classes, .read_count = 3, .class_count = SCREENBLOCK_CLASSES};
}

drawn_kit *drawn_kit_begin(void) {
    drawn_kit *kit = &kit_place;
    *kit = (drawn_kit){.row = {.name = "loans", .title = "Loans", .says = "Which books are out.", .number = 1, .since = 1, .reads = 1}};
    kit->row.need = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_SEE);
    kit->sources[0] = (face_source){.name = "loans", .look = &kit_looks[0]};
    kit->sources[1] = (face_source){.name = "returns", .look = &kit_looks[1]};
    kit->sources[2] = (face_source){.name = "wishes", .look = &kit_looks[2]};
    kit->sources[3] = (face_source){.name = "more", .look = &kit_looks[2]};
    kit->drawn = (screenblock_drawn){.name = "loans", .document = "{}", .sources = kit->sources, .number = 1, .source_count = 1};
    kit_rights(kit);
    return kit;
}

screendoc *drawn_kit_document(uint64_t first, uint64_t second) {
    kit_doc.source_count = second == 0 ? 1 : 2;
    kit_doc.sources[0] = (screendoc_source){.read = &kit_reads[0], .name = core_str_from_cstr("loans"), .shown = {.columns = {first}}};
    kit_doc.sources[1] = (screendoc_source){.read = &kit_reads[1], .name = core_str_from_cstr("returns"), .shown = {.columns = {second}}};
    return &kit_doc;
}

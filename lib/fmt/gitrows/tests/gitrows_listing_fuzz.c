#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/gitrows/tests/gitrows_kit.h"

#define FIFTY GITROWS_KIT_OBJECT GITROWS_KIT_TEN

enum { FUZZ_HEAD = 2, FIELD_WIDTH = 7, PRINT_ROOM = 512, NUMBER_ROOM = 24 };

static const core_str_t g_parts[] = {
    {"100644 blob ", 12},
    {"120000 blob ", 12},
    {"160000 commit ", 14},
    {"040000 tree ", 12},
    {GITROWS_KIT_OBJECT, 40},
    {FIFTY GITROWS_KIT_TEN "aaaa", 64},
    {FIFTY, 39},
    {" ", 1},
    {"      5", 7},
    {"      -", 7},
    {"16777217", 8},
    {"\t", 1},
    {"p", 1},
    {FIFTY FIFTY FIFTY FIFTY, 200},
    {"\n", 1},
    {"\0", 1},
    {"100755 blob " GITROWS_KIT_OBJECT "       5\tp", 62},
    {"160000 commit " GITROWS_KIT_OBJECT "       -\tp", 64},
};

static gitrows_listing g_listing;
static char g_print[PRINT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *head_of(gitrows_mode mode) {
    switch (mode) {
        case GITROWS_PLAIN: return "100644 blob ";
        case GITROWS_EXECUTABLE: return "100755 blob ";
        case GITROWS_LINK: return "120000 blob ";
        case GITROWS_REPOSITORY: return "160000 commit ";
        case GITROWS_NO_MODE:
        default: return "";
    }
}

static void put_size(core_buf_t *into, const gitrows_row *row) {
    char room[NUMBER_ROOM];
    core_buf_t number;
    gitrows_kit_require(core_buf_init(&number, room, sizeof room));
    if (row->mode == GITROWS_REPOSITORY) {
        core_buf_put_char(&number, '-');
    } else {
        core_buf_put_u64(&number, row->size);
    }
    for (size_t width = core_buf_len(&number); width < FIELD_WIDTH; width++) core_buf_put_char(into, ' ');
    core_buf_put_str(into, core_buf_str(&number));
}

static core_str_t print_row(const gitrows_row *row) {
    core_buf_t into;
    gitrows_kit_require(core_buf_init(&into, g_print, sizeof g_print));
    core_buf_put_str(&into, core_str_from_cstr(head_of(row->mode)));
    core_buf_put_str(&into, row->object);
    core_buf_put_char(&into, ' ');
    put_size(&into, row);
    core_buf_put_char(&into, '\t');
    core_buf_put_str(&into, row->path);
    core_buf_put_char(&into, '\0');
    return core_buf_str(&into);
}

static void check_end(core_str_t text, core_str_t rest, gitrows_answer answer) {
    gitrows_row row;
    uint64_t number = g_listing.number;
    bool at_row_end = text.len == 0 || text.ptr[text.len - 1u] == '\0';
    if (answer == GITROWS_MORE) {
        gitrows_kit_require(rest.len == 0 && gitrows_listing_over(&g_listing) == at_row_end);
        return;
    }
    gitrows_kit_require(!gitrows_listing_over(&g_listing));
    gitrows_kit_require(gitrows_listing_next(&g_listing, &rest, &row) == answer && row.number == number);
    gitrows_kit_require(gitrows_listing_next(&g_listing, &rest, &row) == answer && row.number == number);
}

static void check_text(core_str_t text, size_t cut) {
    core_str_t rest = text;
    core_str_t before = text;
    gitrows_row row;
    gitrows_answer answer;
    memset(&g_listing, 0, sizeof g_listing);
    for (answer = gitrows_listing_next(&g_listing, &rest, &row); answer == GITROWS_ROW;
         answer = gitrows_listing_next(&g_listing, &rest, &row)) {
        gitrows_kit_require(core_str_eq(print_row(&row), (core_str_t){before.ptr, before.len - rest.len}));
        before = rest;
    }
    check_end(text, rest, answer);
    gitrows_kit_require(gitrows_kit_same(gitrows_kit_read_listing, text, cut % (text.len + 1u), GITROWS_KIT_PIECE));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const gitrows_kit_parts parts = {g_parts, sizeof g_parts / sizeof g_parts[0]};
    size_t cut;
    if (size < FUZZ_HEAD) return 0;
    cut = data[0] * 256u + data[1];
    data += FUZZ_HEAD;
    size -= FUZZ_HEAD;
    check_text((core_str_t){(const char *)data, size < GITROWS_KIT_PIECE ? size : GITROWS_KIT_PIECE}, cut);
    check_text(gitrows_kit_spell(&parts, data, size), cut);
    return 0;
}

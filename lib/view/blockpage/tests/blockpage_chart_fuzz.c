#include <stdlib.h>
#include <string.h>

#include "lib/view/blockpage/blockpage.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { FUZZ_ARENA = 1048576, FUZZ_ROWS = 131072, FUZZ_TURNS = 40, FUZZ_ROW_MOST = 9, FUZZ_POINT_MOST = 33, FUZZ_LEAST = 8 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_read[FUZZ_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_scratch[FUZZ_ARENA];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool good) {
    if (!good) abort();
}

static const char *fuzz_document(const uint8_t *data) {
    static const char *const names[] = {"Requests", "Own", "A name of forty letters stands at a part"};
    static const char *const values[] = {"asked_count", "taken_cents", "slow_ms_count", "asked_count"};
    static const char *const words[] = {"not known", "?", "nobody has written it down on that day"};
    const char *parts = screendoc_chart_kit_parts;
    if (data[0] % 8 != 0) {
        parts = screendoc_chart_kit_many(1 + data[0] % 5, 1 + data[1] % 5, names[data[2] % 3]);
        parts = screendoc_chart_kit_everywhere(parts, (screendoc_kit_edit){.old = "asked_count", .fresh = values[data[3] % 4]});
    }
    return screendoc_chart_kit_everywhere(parts, (screendoc_kit_edit){.old = "not known", .fresh = words[data[4] % 3]});
}

static void fuzz_value(core_buf_t *text, const char *name, uint8_t drawn) {
    static const char *const values[] = {"", "0", "7", "-7", "123456", "1073741823", "-1073741823", "1073741824", "999999999999999", "1000000000000001",
                                         "null", "\"7\"", "true"};
    const char *value = values[drawn % (sizeof values / sizeof *values)];
    if (*value == '\0') return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
}

static void fuzz_point(core_buf_t *text, uint8_t drawn, uint32_t index) {
    static const char *const days[] = {"2026-12-24", "2025-12-31", "2026-12-26", "", "nonsense"};
    static const char *const states[] = {"own", "disk", "else", ""};
    core_buf_put_str(text, core_str_from_cstr(index == 0 ? "{\"day\":\"" : ",{\"day\":\""));
    core_buf_put_str(text, core_str_from_cstr(days[drawn % 5]));
    core_buf_put_str(text, core_str_from_cstr("\",\"part\":\""));
    core_buf_put_str(text, core_str_from_cstr(states[drawn % 4]));
    core_buf_put_str(text, core_str_from_cstr("\",\"old\":\"A name of forty letters stands at a point\""));
    fuzz_value(text, ",\"asked_count\":", drawn);
    fuzz_value(text, ",\"taken_cents\":", drawn / 2);
    fuzz_value(text, ",\"slow_ms_count\":", drawn / 3);
    fuzz_value(text, ",\"share_count\":", drawn / 5);
    core_buf_put_char(text, '}');
}

static void fuzz_points(core_buf_t *text, const uint8_t *data, size_t size, uint32_t row) {
    uint32_t count = data[5] % FUZZ_POINT_MOST;
    for (uint32_t index = 0; index < count; index++) fuzz_point(text, data[(row * count + index) % size], index);
}

static const char *fuzz_rows(const uint8_t *data, size_t size) {
    static char bytes[FUZZ_ROWS];
    core_buf_t text;
    fuzz_require(core_buf_init(&text, bytes, sizeof bytes));
    for (uint32_t row = 0; row < data[6] % FUZZ_ROW_MOST; row++) {
        core_buf_put_str(&text, core_str_from_cstr(row == 0 ? "[{\"id\":\"r" : ",{\"id\":\"r"));
        core_buf_put_u64(&text, row);
        core_buf_put_str(&text, core_str_from_cstr("\",\"days\":["));
        fuzz_points(&text, data, size, row);
        core_buf_put_str(&text, core_str_from_cstr("],\"parts\":["));
        fuzz_points(&text, data, size, row + 1);
        core_buf_put_str(&text, core_str_from_cstr("]}"));
    }
    core_buf_put_str(&text, core_str_from_cstr(data[6] % FUZZ_ROW_MOST == 0 ? "[]" : "]"));
    fuzz_require(!core_buf_overflow(&text));
    return core_buf_cstr(&text);
}

static bool fuzz_opened(blockpage *build, const uint8_t *data) {
    static blockpage_page page;
    page = (blockpage_page){.title = {"Page", 4}, .person = {"Ash", 3}, .route = {"/", 1}, .block_count = 1, .next_answered = true,
                            .charts_told = (data[7] & 1) != 0, .classes_left_out = data[7] >> 1U & 3U};
    return blockpage_open(build, &page);
}

static void fuzz_drawn(const blockpage_block *block, const uint8_t *data) {
    static char written[BLOCKPAGE_BUFFER_BYTES];
    static blockpage build;
    static screenframe_room room;
    core_arena_t arena;
    core_buf_t lines;
    blockpage_verdict verdict = BLOCKPAGE_SHORTER;
    fuzz_require(core_arena_init(&arena, fuzz_scratch, sizeof fuzz_scratch) && core_buf_init(&lines, written, sizeof written));
    fuzz_require(fuzz_opened(&build, data));
    for (uint32_t turn = 0; turn < FUZZ_TURNS && verdict != BLOCKPAGE_FITS; turn++) {
        fuzz_require(blockpage_put(&build, 0, block, &arena));
        verdict = blockpage_close(&build, &lines, &arena).verdict;
        fuzz_require(verdict != BLOCKPAGE_SPOILT);
    }
    fuzz_require(verdict == BLOCKPAGE_FITS && core_arena_used(&arena) == 0);
    fuzz_require(screenframe_room_of(&room, core_buf_str(&lines), &arena) && screenframe_room_enough(&room));
    fuzz_require(room.values == build.room.values && room.bytes == build.room.bytes && room.components == build.room.components);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static screenframe_source source;
    static blockpage_block block;
    core_arena_t arena;
    if (size < FUZZ_LEAST) return 0;
    const char *said = screendoc_chart_kit_judged(fuzz_document(data));
    fuzz_require(!screendoc_kit_broke(said));
    if (*said != '\0') return 0;
    source = (screenframe_source){.name = {"The figures", 11}, .area = {"the program", 11}, .calm = {"Nothing.", 8}, .one = {"row", 3}, .many = {"rows", 4},
                                  .state = SCREENFRAME_ROWS};
    fuzz_require(core_arena_init(&arena, fuzz_read, sizeof fuzz_read));
    fuzz_require(json_parse(&arena, core_str_from_cstr(fuzz_rows(data, size)), NULL, (json_output_t){&source.rows, NULL}) == JSON_OK);
    block = (blockpage_block){.key = {"b1", 2}, .title = {"Figures", 7}, .doc = screendoc_kit_read(), .sources = &source, .source_count = 1};
    fuzz_drawn(&block, data);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/givelist/givelist.h"

enum { ROWS = 24, ROW_BYTES = 8, KEYS = 8, SIZES = 6, NUMBERS = 12, KINDS = 4, STATES = 5, ORIGINS = 6, MOMENTS = 3, FOLDERS = 2 };

typedef struct fuzz_input {
    uint64_t run;
    uint64_t seed;
    uint8_t folders[FOLDERS];
    uint8_t error;
    uint8_t when;
    uint8_t count;
    uint8_t rows[ROWS][ROW_BYTES];
} fuzz_input;

static const core_str_t g_keys[KEYS] = {{"", 0}, {"a", 1}, {"a/b", 3}, {"a/b/c", 5}, {"ab", 2}, {"a/bc", 4}, {"\0", 1}, {"/a", 2}};
static const uint32_t g_sizes[SIZES] = {0, 1, 700, 2000, GIVELIST_BYTES_MOST, GIVELIST_BYTES_MOST + 1};
static const bool g_origins[KINDS][ORIGINS] = {{false}, {false, true, true}, {false, true, true, true}, {false}};

static fuzz_input g_input;
static givelist_record g_rows[ROWS];
static core_str_t g_folders[FOLDERS];
static uint32_t g_order[ROWS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static givelist_record record_of(const uint8_t *bytes) {
    return (givelist_record){
        .key = g_keys[bytes[0] % KEYS],
        .number = bytes[1] % NUMBERS,
        .size = g_sizes[bytes[2] % SIZES],
        .helped = bytes[3] % 3u,
        .harmed = bytes[3] / 3u % 3u,
        .kind = (givelist_kind)(bytes[4] % KINDS),
        .state = (givelist_state)(bytes[5] % STATES),
        .origin = (givelist_origin)(bytes[6] % ORIGINS),
        .contradicted = bytes[7] % 8 == 1,
    };
}

static uint32_t plain_near(core_str_t left, core_str_t right) {
    core_str_t longer = left.len > right.len ? left : right;
    size_t shared = left.len > right.len ? right.len : left.len;
    if (shared == 0) return 0;
    for (size_t index = 0; index < shared; index++) {
        if (left.ptr[index] != right.ptr[index]) return 0;
    }
    if (left.len == right.len) return 2;
    return longer.ptr[shared] == '/' ? 1 : 0;
}

static uint32_t plain_rank(const givelist_record *record, const givelist_moment *moment) {
    uint32_t first = plain_near(moment->folders[0], record->key);
    uint32_t second = plain_near(moment->folders[1], record->key);
    if ((uint32_t)record->kind != (uint32_t)moment->when) return 0;
    if (moment->when == GIVELIST_CHECK_FAILED) return plain_near(moment->error, record->key) == 2 ? 2 : 0;
    return first > second ? first : second;
}

static bool plain_allowed(const givelist_record *record) {
    if (record->state != GIVELIST_CHECKED || record->contradicted) return false;
    return record->harmed < record->helped + 1 && g_origins[record->kind][record->origin];
}

static bool plain_before(uint32_t left, uint32_t right, const givelist_moment *moment) {
    uint32_t left_rank = plain_rank(&g_rows[left], moment);
    uint32_t right_rank = plain_rank(&g_rows[right], moment);
    if (left_rank != right_rank) return left_rank > right_rank;
    return g_rows[left].number > g_rows[right].number;
}

static uint32_t plain_sorted(const givelist_book *book, const givelist_moment *moment) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < book->count; index++) {
        uint32_t place = count;
        if (!plain_allowed(&g_rows[index]) || plain_rank(&g_rows[index], moment) == 0) continue;
        for (; place > 0 && plain_before(index, g_order[place - 1], moment); place--) g_order[place] = g_order[place - 1];
        g_order[place] = index;
        count++;
    }
    return count;
}

static givelist_answer plain_choose(const givelist_book *book, const givelist_moment *moment) {
    givelist_answer answer = {.group = givelist_group_of(moment->run, moment->seed)};
    uint32_t most = moment->when == GIVELIST_CHECK_FAILED ? 3 : 8;
    uint32_t sorted = answer.group == GIVELIST_CONTROL ? 0 : plain_sorted(book, moment);
    uint32_t taken = 1;
    for (uint32_t place = 0; place < sorted && answer.count < most; place++) {
        const givelist_record *record = &g_rows[g_order[place]];
        uint32_t mark = 1u << record->number;
        if ((taken & mark) != 0 || record->size == 0 || answer.bytes + record->size > GIVELIST_BYTES_MOST) continue;
        taken |= mark;
        answer.numbers[answer.count++] = record->number;
        answer.bytes += record->size;
    }
    return answer;
}

static bool same(const givelist_answer *left, const givelist_answer *right) {
    bool numbers = memcmp(left->numbers, right->numbers, sizeof left->numbers) == 0;
    return numbers && left->count == right->count && left->bytes == right->bytes && left->group == right->group;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    givelist_book book = {.records = g_rows};
    givelist_moment moment = {.folders = g_folders, .folder_count = FOLDERS};
    memset(&g_input, 0, sizeof g_input);
    if (size > 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    book.count = g_input.count % (ROWS + 1u);
    moment.run = g_input.run;
    moment.seed = g_input.seed;
    moment.when = (givelist_when)(g_input.when % MOMENTS);
    moment.error = g_keys[g_input.error % KEYS];
    for (uint32_t index = 0; index < FOLDERS; index++) g_folders[index] = g_keys[g_input.folders[index] % KEYS];
    for (uint32_t index = 0; index < ROWS; index++) g_rows[index] = record_of(g_input.rows[index]);
    givelist_answer answer = givelist_choose(&book, &moment);
    givelist_answer again = givelist_choose(&book, &moment);
    givelist_answer plain = plain_choose(&book, &moment);
    require(same(&answer, &again) && same(&answer, &plain));
    require(answer.count <= (moment.when == GIVELIST_CHECK_FAILED ? 3u : 8u) && answer.bytes <= GIVELIST_BYTES_MOST);
    return 0;
}

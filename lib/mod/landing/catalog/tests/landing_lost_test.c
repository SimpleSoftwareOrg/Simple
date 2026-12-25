#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_orders.h"
#include "lib/mod/landing/catalog/tests/landing_fold.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { ORDERS = 14, LINES = 2, PIECES = 7, FIRST_STORY = 3 };

typedef void (*spoiler)(uint32_t entry, unsigned char *bytes, uint32_t *length);

static landing_fold fold;
static landing_fold lost;
static char room[LANDING_FOLD_ORDER_BYTES];
static unsigned char bytes[LANDING_KIT_BYTES];
static core_str_t wanted[ORDERS];
static uint32_t wanted_count;

static bool is_told(uint32_t story) {
    static const uint32_t stories[] = {FIRST_STORY, 5, 8, 14, 19};
    for (size_t index = 0; index < sizeof stories / sizeof stories[0]; index++) {
        if (stories[index] == story) return true;
    }
    return false;
}

static void read_orders(void) {
    core_str_t one;
    core_str_t rest = {(const char *)landing_orders, landing_orders_len};
    wanted_count = 0;
    while (wanted_count < ORDERS && core_str_split_once(rest, core_str_from_cstr("end\n"), &one, &rest)) wanted[wanted_count++] = one;
}

static uint64_t attempt_of(core_str_t order) {
    uint64_t attempt = 0;
    for (size_t index = sizeof "order " - 1; index < order.len && order.ptr[index] != ' '; index++) {
        attempt = attempt * 10 + (uint64_t)(order.ptr[index] - '0');
    }
    return attempt;
}

static bool is_wanted(uint32_t line) {
    core_buf_t order;
    if (!core_buf_init(&order, room, sizeof room) || !landing_fold_order(&lost, line, &order)) return false;
    for (uint32_t index = 0; index < wanted_count; index++) {
        if (attempt_of(wanted[index]) == lost.open[line - 1].said.attempt) return core_str_eq(core_buf_str(&order), wanted[index]);
    }
    return false;
}

static void feed(landing_fold *into, const landing_kit_line *line, spoiler spoil) {
    const ev_entry *entry = landing_library.entries[line->entry];
    if (line->kind != LANDING_KIT_RECORD) return;
    uint32_t length = line->payload.len;
    memcpy(bytes, line->payload.bytes, length);
    if (spoil != NULL) spoil(line->entry, bytes, &length);
    landing_fold_record(into, line->number, entry, (ev_bytes){.bytes = bytes, .len = length});
}

static void fold_again(const landing_kit_log *log, uint32_t end, spoiler spoil) {
    landing_fold_begin(&lost);
    for (uint32_t index = 0; index <= end; index++) feed(&lost, &log->lines[index], spoil);
}

static uint32_t compare_orders(ctest_t *test, uint32_t *seen) {
    uint32_t count = 0;
    for (uint32_t line = LANDING_LINE_LATEST; line <= LINES; line++) {
        uint32_t attempt = lost.open[line - 1].said.attempt;
        if (attempt == 0) continue;
        CHECK(test, is_wanted(line));
        count += attempt != seen[line - 1];
        seen[line - 1] = attempt;
    }
    return count;
}

static void t_everything_is_lost_at_every_record(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    uint32_t seen[LINES] = {0, 0};
    uint32_t orders = 0;
    read_orders();
    landing_fold_begin(&fold);
    for (uint32_t index = 0; index < log->count && log->lines[index].kind != LANDING_KIT_EMPTY; index++) {
        const landing_kit_line *line = &log->lines[index];
        feed(&fold, line, NULL);
        if (line->kind != LANDING_KIT_RECORD || !is_told(line->story)) continue;
        fold_again(log, index, NULL);
        CHECK(test, memcmp(&fold, &lost, sizeof fold) == 0);
        orders += compare_orders(test, seen);
    }
    CHECK_EQ_U64(test, wanted_count, ORDERS);
    CHECK_EQ_U64(test, orders, ORDERS);
}

static bool is_entry(uint32_t entry, const ev_entry *other) {
    return landing_library.entries[entry] == other;
}

static void without_question_text(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_asked_entry)) *length = sizeof(landing_asked);
    if (is_entry(entry, &landing_asked_entry)) memset(record + offsetof(landing_asked, question_bytes), 0, sizeof(uint16_t));
}

static void without_the_change_that_cleared(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_cleared_entry) && *length != 0) memset(record + offsetof(landing_cleared, change), 0, sizeof(uint32_t));
}

static void without_the_commit_before(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_opened_entry) && *length != 0) memset(record + offsetof(landing_opened, from_commit), 0, LANDING_DIGEST_BYTES);
}

static void without_the_folders_of_a_yes(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_agreed_entry)) *length = sizeof(landing_agreed);
    if (is_entry(entry, &landing_agreed_entry)) memset(record + offsetof(landing_agreed, folders_bytes), 0, sizeof(uint16_t));
}

static void without_the_reds(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_told_entry)) *length = sizeof(landing_told);
    if (is_entry(entry, &landing_told_entry)) record[offsetof(landing_told, named)] = 0;
}

static void without_the_name_of_a_check(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_check_named_entry)) *length = sizeof(landing_check_named);
    if (is_entry(entry, &landing_check_named_entry)) memset(record + offsetof(landing_check_named, name_bytes), 0, 2 * sizeof(uint16_t));
}

static void without_the_key_of_the_build(uint32_t entry, unsigned char *record, uint32_t *length) {
    if (is_entry(entry, &landing_asked_entry) && *length != 0) memset(record + offsetof(landing_asked, key), 0, LANDING_DIGEST_BYTES);
}

static uint32_t wrong_orders(spoiler spoil) {
    const landing_kit_log *log = landing_kit_stories();
    uint32_t wrong = 0;
    landing_fold_begin(&lost);
    for (uint32_t index = 0; index < log->count && log->lines[index].kind != LANDING_KIT_EMPTY; index++) {
        const landing_kit_line *line = &log->lines[index];
        feed(&lost, line, spoil);
        if (line->kind != LANDING_KIT_RECORD || !is_told(line->story) || !is_entry(line->entry, &landing_opened_entry)) continue;
        wrong += !is_wanted(line->payload.bytes[offsetof(landing_opened, line)]);
    }
    return wrong;
}

static void t_an_order_needs_every_piece(ctest_t *test) {
    static const spoiler pieces[PIECES] = {
        without_question_text, without_the_change_that_cleared, without_the_commit_before,    without_the_folders_of_a_yes,
        without_the_reds,      without_the_name_of_a_check,     without_the_key_of_the_build,
    };
    static const uint32_t wrong[PIECES] = {ORDERS, 1, ORDERS, 1, 2, 2, ORDERS};
    read_orders();
    CHECK_EQ_U64(test, wrong_orders(NULL), 0);
    for (uint32_t index = 0; index < PIECES; index++) CHECK_EQ_U64(test, wrong_orders(pieces[index]), wrong[index]);
}

CTEST_SUITE("landing_lost",
            {"everything_is_lost_at_every_record", t_everything_is_lost_at_every_record},
            {"an_order_needs_every_piece", t_an_order_needs_every_piece})

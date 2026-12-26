#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwwarn/tests/hwwarn_kit.h"

enum { FUZZ_LINES_BYTES = 65536 };

static char fuzz_lines_buf[FUZZ_LINES_BYTES];
static char fuzz_first_buf[HWWARN_LOOK_BYTES];
static char fuzz_again_buf[HWWARN_LOOK_BYTES];
static char fuzz_split_buf[HWWARN_LOOK_BYTES];
static core_buf_t fuzz_first_look;
static hwwarn_counts fuzz_first_counts;
static hwwarn_code fuzz_first_code;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_add_piece(core_buf_t *into, uint8_t byte, int64_t *ago) {
    core_str_t piece = {NULL, 0};
    if (byte == 0u) {
        piece = hwwarn_kit_line(HWLINE_FOLD_MEAN, *ago, "barn", HWWARN_KIT_FALL_BASE_KIB + *ago * HWWARN_KIT_FALL_STEP_KIB);
        if (*ago > 0) (*ago)--;
    } else if (byte == 1u) {
        piece = hwwarn_kit_header_str();
    } else if (byte == 2u) {
        piece = hwwarn_kit_line(HWLINE_FOLD_MEAN, *ago, "barn", HWWARN_KIT_CALM_FREE_KIB);
        if (piece.len > 4u) piece.len -= 4u;
    } else if (byte == 3u) {
        piece = hwwarn_kit_line(HWLINE_FOLD_MEAN, *ago, "shed", HWWARN_KIT_CALM_FREE_KIB);
    } else if (byte == 4u) {
        piece = hwwarn_kit_line(HWLINE_FOLD_MEAN, -1, "barn", 1);
    } else if (byte == 5u) {
        piece = core_str_from_cstr("\n");
    }
    if (piece.len > 0u) core_buf_put_str(into, piece);
    else core_buf_put_char(into, (char)byte);
}

static core_str_t fuzz_build_lines(const uint8_t *bytes, size_t length) {
    core_buf_t into;
    int64_t ago = 60;
    (void)core_buf_init(&into, fuzz_lines_buf, sizeof fuzz_lines_buf);
    for (size_t index = 0; index < length && !core_buf_overflow(&into); index++) {
        fuzz_add_piece(&into, bytes[index], &ago);
    }
    return core_buf_str(&into);
}

static bool same_counts(const hwwarn_counts *left, const hwwarn_counts *right) {
    return left->used == right->used && left->skipped == right->skipped && left->ahead == right->ahead
        && left->renamed == right->renamed && left->odd_wear == right->odd_wear && left->alarms == right->alarms
        && left->wrong_setting == right->wrong_setting;
}

static void fuzz_check_same(core_buf_t *look, hwwarn_code code) {
    fuzz_require(code == fuzz_first_code);
    fuzz_require(same_counts(&hwwarn_kit_warn.counts, &fuzz_first_counts));
    fuzz_require(core_str_eq(core_buf_str(look), core_buf_str(&fuzz_first_look)));
}

static void fuzz_check_split(core_str_t settings, core_str_t wear, core_str_t lines) {
    core_str_t front = {NULL, 0};
    core_str_t back = {NULL, 0};
    core_buf_t split_look;
    if (!core_str_split_once(lines, core_str_from_cstr("\n"), &front, &back)) return;
    hwwarn_kit_reset_plain("");
    hwwarn_kit_warn.settings = settings;
    hwwarn_kit_warn.wear_text = wear;
    hwwarn_kit_set_file(hwwarn_kit_first_file);
    hwwarn_kit_raw_len(front.ptr, front.len);
    hwwarn_kit_raw("\n");
    hwwarn_kit_set_file("hw1m-20270115T044100000.csv");
    hwwarn_kit_raw_len(back.ptr, back.len);
    (void)core_buf_init(&split_look, fuzz_split_buf, sizeof fuzz_split_buf);
    fuzz_check_same(&split_look, hwwarn_look(&hwwarn_kit_warn, &split_look));
}

static void fuzz_check_one(core_str_t settings, core_str_t wear, core_str_t lines) {
    core_buf_t second_look;
    alarmline_look parsed;
    hwwarn_kit_reset_plain("");
    hwwarn_kit_warn.settings = settings;
    hwwarn_kit_warn.wear_text = wear;
    hwwarn_kit_set_file(hwwarn_kit_first_file);
    hwwarn_kit_raw_len(lines.ptr, lines.len);
    (void)core_buf_init(&fuzz_first_look, fuzz_first_buf, sizeof fuzz_first_buf);
    fuzz_first_code = hwwarn_look(&hwwarn_kit_warn, &fuzz_first_look);
    fuzz_first_counts = hwwarn_kit_warn.counts;
    if (fuzz_first_code == HWWARN_DONE) {
        fuzz_require(alarmline_read_look(core_buf_str(&fuzz_first_look), &parsed));
        fuzz_require(parsed.count == fuzz_first_counts.alarms);
    } else {
        fuzz_require(core_buf_len(&fuzz_first_look) == 0u);
    }
    (void)core_buf_init(&second_look, fuzz_again_buf, sizeof fuzz_again_buf);
    fuzz_check_same(&second_look, hwwarn_look(&hwwarn_kit_warn, &second_look));
    fuzz_check_split(settings, wear, lines);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t rest;
    size_t cut_settings;
    size_t cut_wear;
    core_str_t settings;
    core_str_t wear;
    core_str_t lines;
    if (size < 2u) return 0;
    rest = size - 2u;
    cut_settings = data[0] % (rest + 1u);
    cut_wear = data[1] % (rest - cut_settings + 1u);
    settings = (core_str_t){(const char *)data + 2u, cut_settings};
    wear = (core_str_t){(const char *)data + 2u + cut_settings, cut_wear};
    lines = fuzz_build_lines(data + 2u + cut_settings + cut_wear, rest - cut_settings - cut_wear);
    fuzz_check_one(settings, wear, lines);
    return 0;
}

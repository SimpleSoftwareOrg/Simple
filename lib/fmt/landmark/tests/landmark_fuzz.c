#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landmark/tests/landmark_kit.h"

static landmark_mark fuzz_mark;
static landmark_mark fuzz_parsed;
static landmark_mark fuzz_again;
static landmark_kit_output fuzz_output;

static landmark_mark fuzz_offer;
static core_buf_t fuzz_author;
static core_buf_t fuzz_author_again;
static char fuzz_author_room[LANDMARK_KIT_BUFFER_BYTES];
static char fuzz_again_room[LANDMARK_KIT_BUFFER_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_offer(core_str_t input) {
    (void)core_buf_init(&fuzz_author, fuzz_author_room, sizeof fuzz_author_room);
    if (landmark_read_offer(input, &fuzz_offer, &fuzz_author).fault != LANDMARK_FINE) {
        require(fuzz_offer.break_count == 0u && core_buf_len(&fuzz_author) == 0u);
        return;
    }
    core_str_t author = core_buf_str(&fuzz_author);
    landmark_kit_fill_mark(&fuzz_mark);
    fuzz_mark.break_count = fuzz_offer.break_count;
    memcpy(fuzz_mark.breaks, fuzz_offer.breaks, sizeof fuzz_mark.breaks);
    core_str_t landed = landmark_kit_write(&fuzz_output, author, &fuzz_mark);
    require(fuzz_output.refusal.fault == LANDMARK_FINE || fuzz_output.refusal.fault == LANDMARK_TOO_LONG);
    if (fuzz_output.refusal.fault == LANDMARK_FINE) {
        require(landmark_read(landed, &fuzz_again).fault == LANDMARK_FINE);
        require(landmark_kit_marks_equal(&fuzz_mark, &fuzz_again));
    }
    (void)core_buf_init(&fuzz_author_again, fuzz_again_room, sizeof fuzz_again_room);
    require(landmark_read_offer(author, &fuzz_offer, &fuzz_author_again).fault == LANDMARK_FINE);
    require(fuzz_offer.break_count == 0u && core_str_eq(author, core_buf_str(&fuzz_author_again)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    landmark_refusal refusal = landmark_read(input, &fuzz_parsed);
    if (refusal.fault != LANDMARK_FINE) {
        require(fuzz_parsed.landing == 0u && fuzz_parsed.change_count == 0u && fuzz_parsed.break_count == 0u);
    } else {
        require(fuzz_parsed.landing > 0u && fuzz_parsed.place >= 1u && fuzz_parsed.place <= fuzz_parsed.total);
        require(fuzz_parsed.change_count >= 1u && fuzz_parsed.change_count <= LANDMARK_CHANGES_MOST);
        require(fuzz_parsed.break_count <= LANDMARK_BREAKS_MOST);
        require(fuzz_parsed.question.len == LANDMARK_QUESTION_HEX);
    }
    landmark_kit_fill_mark(&fuzz_mark);
    core_str_t written = landmark_kit_write(&fuzz_output, input, &fuzz_mark);
    if (fuzz_output.refusal.fault == LANDMARK_FINE) {
        landmark_refusal back = landmark_read(written, &fuzz_again);
        require(back.fault == LANDMARK_FINE);
        require(landmark_kit_marks_equal(&fuzz_mark, &fuzz_again));
    } else {
        require(core_buf_len(&fuzz_output.buf) == 0u);
    }
    check_offer(input);
    return 0;
}

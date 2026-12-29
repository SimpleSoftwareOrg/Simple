#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/pushoffer/pushoffer.h"

enum { FUZZ_MAX_INPUT = 65536, FUZZ_PREFIX_LEN = 31 };

static pushoffer_reader whole_reader;
static pushoffer_reader piece_reader;
static pushoffer_offer whole_offer;
static pushoffer_offer piece_offer;
static const pushoffer_offer zero_offer;
static char joined_input[FUZZ_MAX_INPUT + FUZZ_PREFIX_LEN];
static char answer_whole[PUSHOFFER_ANSWER_BYTES];
static char answer_piece[PUSHOFFER_ANSWER_BYTES];
static core_buf_t buf_whole;
static core_buf_t buf_piece;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_packets(core_str_t bytes) {
    size_t offset = 0;
    fuzz_require(bytes.len >= 4);
    while (offset < bytes.len) {
        uint32_t length = 0;
        fuzz_require(bytes.len - offset >= 4);
        for (size_t index = 0; index < 4; index++) {
            int digit = core_parse_hex_nibble(bytes.ptr[offset + index]);
            fuzz_require(digit >= 0);
            length = length * 16u + (uint32_t)digit;
        }
        if (length == 0) {
            fuzz_require(offset + 4 == bytes.len);
            return;
        }
        fuzz_require(length >= 4 && length <= bytes.len - offset);
        offset += length;
    }
    abort();
}

static void check_fine_offer(const pushoffer_reader *reader, const pushoffer_offer *offer) {
    static const char *const words[] = {"", "item-", "pr-", "push-"};
    char expected[PUSHOFFER_NAME_BYTES];
    core_buf_t builder;
    fuzz_require(reader->command_count == 1);
    fuzz_require(offer->word >= PUSHOFFER_ITEM && offer->word <= PUSHOFFER_PUSH);
    fuzz_require(offer->number >= 1);
    (void)core_buf_init(&builder, expected, sizeof expected);
    core_buf_put_str(&builder, core_str_from_cstr("refs/for/latest/"));
    core_buf_put_str(&builder, core_str_from_cstr(words[offer->word]));
    core_buf_put_u64(&builder, offer->number);
    fuzz_require(core_str_eq(offer->name, core_buf_str(&builder)));
}

static void check_answer_pair(bool first, bool second) {
    fuzz_require(first == second);
    fuzz_require(core_str_eq(core_buf_str(&buf_whole), core_buf_str(&buf_piece)));
    if (first) {
        check_packets(core_buf_str(&buf_whole));
    }
}

static void compare_readers(void) {
    fuzz_require(whole_reader.state == piece_reader.state);
    fuzz_require(whole_reader.fault == piece_reader.fault);
    fuzz_require(whole_reader.command_count == piece_reader.command_count);
    fuzz_require(whole_reader.option_count == piece_reader.option_count);
    fuzz_require(memcmp(whole_reader.commands, piece_reader.commands, sizeof whole_reader.commands) == 0);
    fuzz_require(memcmp(whole_reader.options, piece_reader.options, sizeof whole_reader.options) == 0);
}

static void check_answers(const pushoffer_place *place) {
    core_str_t reason = core_str_from_cstr("no");
    (void)core_buf_init(&buf_whole, answer_whole, sizeof answer_whole);
    (void)core_buf_init(&buf_piece, answer_piece, sizeof answer_piece);
    check_answer_pair(pushoffer_greet(&whole_reader, &buf_whole), pushoffer_greet(&piece_reader, &buf_piece));
    (void)core_buf_init(&buf_whole, answer_whole, sizeof answer_whole);
    (void)core_buf_init(&buf_piece, answer_piece, sizeof answer_piece);
    check_answer_pair(pushoffer_take(&whole_reader, place, &buf_whole), pushoffer_take(&piece_reader, place, &buf_piece));
    (void)core_buf_init(&buf_whole, answer_whole, sizeof answer_whole);
    (void)core_buf_init(&buf_piece, answer_piece, sizeof answer_piece);
    check_answer_pair(pushoffer_refuse(&whole_reader, reason, &buf_whole), pushoffer_refuse(&piece_reader, reason, &buf_piece));
}

static void run_case(core_str_t input, size_t step) {
    pushoffer_place place = {core_str_from_cstr("refs/change/57/2"), {NULL, 0}};
    pushoffer_refusal refusal_whole;
    pushoffer_refusal refusal_piece;
    pushoffer_start(&whole_reader);
    (void)pushoffer_feed(&whole_reader, input);
    pushoffer_start(&piece_reader);
    for (size_t offset = 0; offset < input.len; offset += step) {
        size_t take = input.len - offset < step ? input.len - offset : step;
        (void)pushoffer_feed(&piece_reader, (core_str_t){input.ptr + offset, take});
    }
    compare_readers();
    refusal_whole = pushoffer_judge(&whole_reader, &whole_offer);
    refusal_piece = pushoffer_judge(&piece_reader, &piece_offer);
    fuzz_require(refusal_whole == refusal_piece);
    if (refusal_whole != PUSHOFFER_FINE) {
        fuzz_require(memcmp(&whole_offer, &zero_offer, sizeof whole_offer) == 0);
    } else {
        check_fine_offer(&whole_reader, &whole_offer);
        place.commit = whole_offer.commit;
    }
    check_answers(&place);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char prefix[FUZZ_PREFIX_LEN + 1] = "001bversion=1\0push-options\n0000";
    size_t step;
    size_t rest;
    if (size == 0) {
        return 0;
    }
    step = (size_t)(data[0] & 0x3Fu) + 1u;
    rest = size - 1u;
    if (rest > FUZZ_MAX_INPUT) {
        rest = FUZZ_MAX_INPUT;
    }
    if ((data[0] & 0x80u) != 0u) {
        memcpy(joined_input, prefix, FUZZ_PREFIX_LEN);
        if (rest > 0) {
            memcpy(joined_input + FUZZ_PREFIX_LEN, data + 1, rest);
        }
        run_case((core_str_t){joined_input, FUZZ_PREFIX_LEN + rest}, step);
    } else {
        run_case((core_str_t){(const char *)(data + 1), rest}, step);
    }
    return 0;
}

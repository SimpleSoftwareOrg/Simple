#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"
#include "lib/fmt/sha256/sha256.h"

enum { SAMPLE_BYTES = 5000, SAMPLE_NUMBER = 7 };

static unsigned char sample_bytes[SAMPLE_BYTES];
static unsigned char wire_bytes[BOOKCOPY_WIRE_BYTES];
static unsigned char changed_bytes[BOOKCOPY_WIRE_BYTES + 1u];
static unsigned char list_bytes[LISTFRAME_MOST_BYTES];
static listframe list_work;

static void fill_raw_frame(unsigned char out[BOOKCOPY_WIRE_BYTES], uint16_t kind, const bookcopy_book *book) {
    bookcopy_wire wire = {.length = BOOKCOPY_WIRE_BYTES, .kind = kind, .book = *book};
    uint8_t digest[SHA256_BYTES] = {0};
    (void)sha256_of(&wire, sizeof wire, digest);
    memcpy(wire.sum, digest, sizeof wire.sum);
    memcpy(out, &wire, sizeof wire);
}

static void t_the_two_messages_have_fixed_bytes(ctest_t *test) {
    static const unsigned char offer_head[16] = {0x40, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00,
                                                 0x1e, 0x4b, 0x7b, 0x81, 0x00, 0x00, 0x00, 0x00};
    static const unsigned char have_head[16] = {0x40, 0x00, 0x00, 0x00, 0x02, 0x01, 0x00, 0x00,
                                                0xf5, 0xc0, 0x6c, 0x6b, 0x00, 0x00, 0x00, 0x00};
    static const unsigned char body_bytes[48] = {
        0x75, 0xe1, 0x71, 0xb5, 0x85, 0xe4, 0xe4, 0x6e, 0x1a, 0x20, 0xcd, 0xc3, 0x36, 0x1b, 0xb8, 0x46,
        0x89, 0x20, 0x35, 0xf5, 0x78, 0xc4, 0x78, 0x1c, 0x03, 0x3f, 0x24, 0x41, 0x60, 0x58, 0x32, 0xfa,
        0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    bookcopy_book book = {0};
    bookcopy_book read_back = {0};
    CHECK(test, bookcopy_kit_make(&book, sample_bytes, SAMPLE_BYTES, 1));
    book.number = SAMPLE_NUMBER;
    CHECK_EQ_U64(test, bookcopy_wire_write(wire_bytes, BOOKCOPY_OFFER, &book), BOOKCOPY_WIRE_BYTES);
    CHECK(test, memcmp(wire_bytes, offer_head, sizeof offer_head) == 0);
    CHECK(test, memcmp(wire_bytes + sizeof offer_head, body_bytes, sizeof body_bytes) == 0);
    CHECK_EQ_U64(test, bookcopy_wire_read(wire_bytes, BOOKCOPY_WIRE_BYTES, &read_back), BOOKCOPY_OFFER);
    CHECK(test, bookcopy_same_book(&book, &read_back));
    CHECK_EQ_U64(test, bookcopy_wire_write(wire_bytes, BOOKCOPY_HAVE, &book), BOOKCOPY_WIRE_BYTES);
    CHECK(test, memcmp(wire_bytes, have_head, sizeof have_head) == 0);
    CHECK(test, memcmp(wire_bytes + sizeof have_head, body_bytes, sizeof body_bytes) == 0);
}

static void check_flipped_bits(ctest_t *test, uint16_t kind, const bookcopy_book *book) {
    bookcopy_book out = {0};
    CHECK_EQ_U64(test, bookcopy_wire_write(wire_bytes, kind, book), BOOKCOPY_WIRE_BYTES);
    for (uint32_t bit = 0; bit < BOOKCOPY_WIRE_BYTES * 8u; bit++) {
        memcpy(changed_bytes, wire_bytes, BOOKCOPY_WIRE_BYTES);
        changed_bytes[bit / 8u] ^= 1u << (bit % 8u);
        out.number = 99;
        CHECK_EQ_U64(test, bookcopy_wire_read(changed_bytes, BOOKCOPY_WIRE_BYTES, &out), 0);
        CHECK(test, bookcopy_book_zero(&out));
    }
    CHECK_EQ_U64(test, bookcopy_wire_read(wire_bytes, BOOKCOPY_WIRE_BYTES - 1u, &out), 0);
    CHECK(test, bookcopy_book_zero(&out));
    memcpy(changed_bytes, wire_bytes, BOOKCOPY_WIRE_BYTES);
    changed_bytes[BOOKCOPY_WIRE_BYTES] = 0;
    CHECK_EQ_U64(test, bookcopy_wire_read(changed_bytes, BOOKCOPY_WIRE_BYTES + 1u, &out), 0);
    CHECK(test, bookcopy_book_zero(&out));
}

static void t_one_changed_bit_is_refused(ctest_t *test) {
    bookcopy_book book = {0};
    CHECK(test, bookcopy_kit_make(&book, sample_bytes, SAMPLE_BYTES, 1));
    book.number = SAMPLE_NUMBER;
    check_flipped_bits(test, BOOKCOPY_OFFER, &book);
    check_flipped_bits(test, BOOKCOPY_HAVE, &book);
}

static void check_edge_book(ctest_t *test, const bookcopy_book *book, uint16_t expect) {
    bookcopy_book out = {0};
    fill_raw_frame(wire_bytes, BOOKCOPY_OFFER, book);
    CHECK_EQ_U64(test, bookcopy_wire_read(wire_bytes, BOOKCOPY_WIRE_BYTES, &out), expect);
}

static void t_numbers_at_their_edges(ctest_t *test) {
    bookcopy_book book = {.number = 0, .bytes = 100};
    check_edge_book(test, &book, 0);
    book.number = 1;
    check_edge_book(test, &book, BOOKCOPY_OFFER);
    book.number = INT64_MAX;
    check_edge_book(test, &book, BOOKCOPY_OFFER);
    book.number = (uint64_t)INT64_MAX + 1u;
    check_edge_book(test, &book, 0);
    book.number = 1;
    book.bytes = 0;
    check_edge_book(test, &book, 0);
    book.bytes = 1;
    check_edge_book(test, &book, BOOKCOPY_OFFER);
    book.bytes = BOOKCOPY_BOOK_BYTES;
    check_edge_book(test, &book, BOOKCOPY_OFFER);
    book.bytes = BOOKCOPY_BOOK_BYTES + 1u;
    check_edge_book(test, &book, 0);
    book.bytes = 1;
    book.zero = 1;
    check_edge_book(test, &book, 0);
}

static void t_the_frames_of_the_lists_are_others(ctest_t *test) {
    bookcopy_book book = {0};
    bookcopy_book out = {0};
    uint32_t length = 0;
    CHECK(test, bookcopy_kit_make(&book, sample_bytes, SAMPLE_BYTES, 1));
    book.number = SAMPLE_NUMBER;
    memset(&list_work, 0, sizeof list_work);
    list_work.kind = LISTFRAME_ASK;
    CHECK_EQ_I64(test, listframe_write(list_bytes, &length, &list_work), LISTFRAME_OK);
    CHECK_EQ_U64(test, bookcopy_wire_read(list_bytes, length, &out), 0);
    memset(&list_work, 0, sizeof list_work);
    list_work.kind = LISTFRAME_PART;
    list_work.count = 1;
    list_work.bytes = sample_bytes;
    list_work.body.part.whole = 1;
    CHECK_EQ_I64(test, listframe_write(list_bytes, &length, &list_work), LISTFRAME_OK);
    CHECK_EQ_U64(test, bookcopy_wire_read(list_bytes, length, &out), 0);
    CHECK_EQ_U64(test, bookcopy_wire_write(wire_bytes, BOOKCOPY_OFFER, &book), BOOKCOPY_WIRE_BYTES);
    CHECK_EQ_I64(test, listframe_read(wire_bytes, BOOKCOPY_WIRE_BYTES, &list_work), LISTFRAME_BAD_KIND);
    CHECK_EQ_U64(test, bookcopy_wire_write(wire_bytes, BOOKCOPY_HAVE, &book), BOOKCOPY_WIRE_BYTES);
    CHECK_EQ_I64(test, listframe_read(wire_bytes, BOOKCOPY_WIRE_BYTES, &list_work), LISTFRAME_BAD_KIND);
}

CTEST_SUITE("bookcopy_wire",
            {"the_two_messages_have_fixed_bytes", t_the_two_messages_have_fixed_bytes},
            {"one_changed_bit_is_refused", t_one_changed_bit_is_refused},
            {"numbers_at_their_edges", t_numbers_at_their_edges},
            {"the_frames_of_the_lists_are_others", t_the_frames_of_the_lists_are_others})

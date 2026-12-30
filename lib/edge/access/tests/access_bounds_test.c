#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/edge/access/tests/edgekit.h"

enum {
    ENFORCE = EDGEKIT_MODE_ENFORCE,
    LOG = EDGEKIT_MODE_LOG,
    LONGEST_KEY_NAME = 128,
    LONGEST_ADDRESS = 254,
    HEADERS_AT_CAP = 3328,
    BODY_AT_CAP = 61440,
    FIXED_BYTES = 56,
    FULL_EVENT = FIXED_BYTES + 4 + 8 + 15 + HEADERS_AT_CAP + BODY_AT_CAP,
    WORK_NEED = 38959,
    PLACES = 16,
    MARK = 0x5A,
    MARK_BYTES = 1024,
    MEMORY_BYTES = EDGEKIT_EVENT_BYTES + MARK_BYTES,
    LINE_ROOM = 1024,
    SMALL_ROOM = 100
};

static const char letters_k[] = "a2tr";
static const char letters_a[] = "YWFh";
static _Alignas(PLACES) unsigned char memory[MEMORY_BYTES];
static unsigned char first_event[EDGEKIT_EVENT_BYTES];
static char line[LINE_ROOM];
static edgekit_outcome outcome;

static void put_text(core_buf_t *out, const char *text) { core_buf_put_str(out, core_str_from_cstr(text)); }

static void put_threes(core_buf_t *out, const char *four_signs, size_t letters) {
    for (size_t written = 0; written < letters; written += 3) {
        put_text(out, four_signs);
    }
}

static bool ran_with_line(uint8_t mode) {
    edgekit_form form = edgekit_forms[EDGEKIT_FORM_POST];
    form.headers = line;
    if (!edgekit_setup(EDGEKIT_NORMAL, mode) || !edgekit_build(&form, EDGEKIT_NONE)) {
        return false;
    }
    (void)edgekit_run(&outcome);
    return edgekit_valid(&outcome);
}

static bool ran_with_key_name(const char *last_signs) {
    core_buf_t out;
    memset(line, 0, sizeof line);
    if (!core_buf_init(&out, line, sizeof line)) {
        return false;
    }
    put_text(&out, "Cf-Access-Jwt-Assertion: eyAgImFsZyI6IlJTMjU2Iiwia2lkIjoi");
    put_threes(&out, letters_k, LONGEST_KEY_NAME - 2);
    put_text(&out, last_signs);
    put_text(&out, ".e30.AAAA\r\n");
    return !core_buf_overflow(&out) && ran_with_line(ENFORCE);
}

static bool all_letters(core_str_t part, char letter, size_t wanted) {
    size_t same = 0;
    while (same < part.len && part.ptr[same] == letter) {
        same++;
    }
    return part.len == wanted && same == wanted;
}

static void t_a_key_name_of_128_signs_is_kept_and_a_longer_one_is_not(ctest_t *test) {
    CHECK(test, ran_with_key_name("a2siIH0"));
    CHECK_EQ_U64(test, outcome.check.verdict, 7);
    CHECK(test, all_letters(outcome.kid, 'k', LONGEST_KEY_NAME));
    CHECK(test, ran_with_key_name("a2trIn0"));
    CHECK_EQ_U64(test, outcome.check.verdict, 6);
    CHECK_EQ_U64(test, outcome.kid.len, 0);
}

static void t_an_unchecked_address_of_254_signs_is_kept(ctest_t *test) {
    core_buf_t out;
    memset(line, 0, sizeof line);
    CHECK(test, core_buf_init(&out, line, sizeof line));
    put_text(&out, "Cf-Access-Jwt-Assertion: eyJhbGciOiJSUzI1NiIsImtpZCI6IngifQ.eyAgImVtYWlsIjoi");
    put_threes(&out, letters_a, LONGEST_ADDRESS - 2);
    put_text(&out, "YWEifQ.AAAA\r\n");
    CHECK(test, !core_buf_overflow(&out) && ran_with_line(LOG));
    CHECK_EQ_U64(test, outcome.returned, EDGE_RECEIVED);
    CHECK(test, all_letters(outcome.claim, 'a', LONGEST_ADDRESS));
    CHECK_EQ_U64(test, outcome.email.len, 0);
}

static edge_rc run_at(size_t place, uint32_t capacity) {
    edge_out out = {memory + place, capacity, 0};
    edge_rc returned = edge_access_frame(edgekit_config(), edgekit_frame(), edgekit_conn, &out);
    (void)edgekit_read(memory + place, out.len, returned, &outcome);
    return returned;
}

static bool marked(size_t place, size_t bytes) {
    size_t same = 0;
    while (same < bytes && place + same < sizeof memory && memory[place + same] == MARK) {
        same++;
    }
    return same == bytes;
}

static bool full_request(edgekit_token token, uint8_t mode) {
    edgekit_form form = {.line = "POST /mcp HTTP/1.1", .mcp_bytes = {1000, 1328, 1000}, .body_bytes = BODY_AT_CAP};
    memset(memory, MARK, sizeof memory);
    return edgekit_setup(EDGEKIT_NORMAL, mode) && edgekit_build(&form, token);
}

static void fits_exactly(ctest_t *test, edgekit_token token, uint8_t mode) {
    CHECK(test, full_request(token, mode));
    CHECK_EQ_U64(test, run_at(0, FULL_EVENT), EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.len, FULL_EVENT);
    CHECK_EQ_U64(test, outcome.email.len + outcome.claim.len, 15);
    CHECK(test, all_letters(outcome.name, 'n', 1000) && all_letters(outcome.body, 'b', BODY_AT_CAP));
    CHECK(test, marked(FULL_EVENT, MARK_BYTES));
    CHECK(test, full_request(token, mode));
    CHECK_EQ_U64(test, run_at(0, FULL_EVENT - 1), EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.status, 500);
    CHECK_EQ_U64(test, outcome.len, HTTP_REFUSED_BYTES);
    CHECK(test, marked(FULL_EVENT - 1, MARK_BYTES));
}

static void t_an_event_with_every_part_fits_to_the_byte(ctest_t *test) {
    fits_exactly(test, EDGEKIT_PERSON, ENFORCE);
    fits_exactly(test, EDGEKIT_PERSON_BAD, LOG);
}

static bool small_request(void) {
    edgekit_case item = edgekit_named("post_mcp", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE);
    memset(memory, MARK, sizeof memory);
    return edgekit_build_case(&item);
}

static void t_the_place_of_the_memory_does_not_matter(ctest_t *test) {
    CHECK(test, small_request());
    CHECK_EQ_U64(test, run_at(0, WORK_NEED), EDGE_RECEIVED);
    memcpy(first_event, memory, sizeof first_event);
    for (size_t place = 1; place < PLACES; place++) {
        CHECK(test, small_request());
        CHECK_EQ_U64(test, run_at(place, WORK_NEED), EDGE_RECEIVED);
        CHECK_EQ_MEM(test, memory + place, outcome.len, first_event, outcome.len);
        CHECK(test, marked(0, place) && marked(place + WORK_NEED, MARK_BYTES));
    }
}

static void t_a_damaged_frame_is_wiped_in_its_room_only(ctest_t *test) {
    edge_frame *frame = edgekit_frame();
    CHECK(test, small_request());
    frame->capacity = SMALL_ROOM;
    memset(frame->bytes, MARK, SMALL_ROOM + MARK_BYTES);
    frame->len = SMALL_ROOM + MARK_BYTES;
    CHECK_EQ_U64(test, run_at(0, WORK_NEED), EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.status, 500);
    CHECK(test, edgekit_zero(frame->bytes, SMALL_ROOM));
    CHECK_EQ_MEM(test, frame->bytes + SMALL_ROOM, MARK_BYTES, memory + WORK_NEED, MARK_BYTES);
}

CTEST_SUITE("access_bounds",
            {"a_key_name_of_128_signs_is_kept_and_a_longer_one_is_not",
             t_a_key_name_of_128_signs_is_kept_and_a_longer_one_is_not},
            {"an_unchecked_address_of_254_signs_is_kept", t_an_unchecked_address_of_254_signs_is_kept},
            {"an_event_with_every_part_fits_to_the_byte", t_an_event_with_every_part_fits_to_the_byte},
            {"the_place_of_the_memory_does_not_matter", t_the_place_of_the_memory_does_not_matter},
            {"a_damaged_frame_is_wiped_in_its_room_only", t_a_damaged_frame_is_wiped_in_its_room_only})

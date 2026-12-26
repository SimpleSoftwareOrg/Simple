#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/tests/personseal_kit.h"

enum { BYTE_BITS = 8, GUARD_BYTES = 8, GUARD = 0xC3, NUMBER_BITS = 32 };

static const char ada[] = "ada@club.example";
static char long_text[PERSONSEAL_TEXT_MOST + 1];

static const size_t mosts[PERSONSEAL_TEXT_SORTS] = {254, 128,  40,   64,    96,  480,   2000, 4096, 4096, 16384,
                                                    96,  4096, 16384, 500, 16384, 2000, 2048, 64,   16384};

static core_str_t text_of(size_t length) {
    memset(long_text, 'w', sizeof long_text);
    return (core_str_t){long_text, length};
}

static bool same(core_str_t left, core_str_t right) { return core_str_eq(left, right); }

static void t_the_longest(ctest_t *test) {
    for (uint8_t sort = 1; sort <= PERSONSEAL_TEXT_SORTS; sort++) {
        personseal_label label = personseal_kit_label(sort);
        size_t most = mosts[sort - 1u];
        core_str_t sealed = personseal_kit_seal(&label, text_of(most));
        CHECK_EQ_U64(test, personseal_most(sort), most);
        CHECK_EQ_U64(test, sealed.len, most + 28u);
        CHECK_EQ_I64(test, personseal_kit_open(&label, sealed), PERSONSEAL_OK);
        CHECK(test, same(personseal_kit_opened(), (core_str_t){long_text, most}));
        CHECK(test, personseal_kit_seal(&label, text_of(most + 1u)).ptr == NULL);
    }
    CHECK_EQ_U64(test, personseal_most(0), 0);
    CHECK_EQ_U64(test, personseal_most(PERSONSEAL_TEXT_SORTS + 1), 0);
    CHECK_EQ_U64(test, personseal_most(UINT8_MAX), 0);
}

static void t_longer_than_its_sort(ctest_t *test) {
    personseal_label name = personseal_kit_label(PERSONSEAL_NAME);
    personseal_label address = personseal_kit_label(PERSONSEAL_ADDRESS);
    core_str_t sealed = personseal_kit_seal(&address, text_of(PERSONSEAL_NAME_MOST + 1));
    CHECK_EQ_I64(test, personseal_kit_open(&address, sealed), PERSONSEAL_OK);
    CHECK_EQ_I64(test, personseal_kit_open(&name, sealed), PERSONSEAL_DAMAGED);
    CHECK_EQ_U64(test, personseal_kit_opened().len, 0);
}

static void t_each_sort_as_itself(ctest_t *test) {
    for (uint8_t sealed_as = 1; sealed_as <= PERSONSEAL_TEXT_SORTS; sealed_as++) {
        personseal_label label = personseal_kit_label(sealed_as);
        core_str_t sealed = personseal_kit_seal(&label, core_str_from_cstr(ada));
        for (uint8_t opened_as = 1; opened_as <= PERSONSEAL_TEXT_SORTS; opened_as++) {
            label.text_sort = opened_as;
            personseal_rc expected = opened_as == sealed_as ? PERSONSEAL_OK : PERSONSEAL_DAMAGED;
            CHECK_EQ_I64(test, personseal_kit_open(&label, sealed), expected);
        }
    }
}

static void refused(ctest_t *test, const personseal_label *label, core_str_t sealed) {
    CHECK_EQ_I64(test, personseal_kit_open(label, sealed), PERSONSEAL_DAMAGED);
    CHECK(test, personseal_kit_opened_zero());
}

static void t_another_label(ctest_t *test) {
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    core_str_t sealed = personseal_kit_seal(&label, core_str_from_cstr(ada));
    personseal_label other = label;
    for (uint32_t bit = 0; bit < NUMBER_BITS; bit++) {
        other.key_number = label.key_number ^ (UINT32_C(1) << bit);
        refused(test, &other, sealed);
    }
    other = label;
    other.key_sort = PERSONSEAL_OF_INVITATION;
    refused(test, &other, sealed);
    other.key_sort = PERSONSEAL_OF_WAITING;
    refused(test, &other, sealed);
    other = label;
    other.key_version = 2;
    refused(test, &other, sealed);
}

static void t_another_key(ctest_t *test) {
    uint8_t text[sizeof ada];
    personseal_room room = {text, sizeof text, 0};
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    core_str_t sealed = personseal_kit_seal(&label, core_str_from_cstr(ada));
    CHECK_EQ_I64(test, personseal_open(personseal_kit_other_key, &label, sealed, &room), PERSONSEAL_DAMAGED);
    CHECK_EQ_I64(test, personseal_open(personseal_kit_key, &label, sealed, &room), PERSONSEAL_OK);
}

static void t_every_bit(ctest_t *test) {
    uint8_t changed[sizeof ada - 1u + PERSONSEAL_ADDED_BYTES];
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    core_str_t sealed = personseal_kit_seal(&label, core_str_from_cstr(ada));
    CHECK_EQ_U64(test, sealed.len, sizeof changed);
    memcpy(changed, sealed.ptr, sizeof changed);
    for (size_t bit = 0; bit < sizeof changed * BYTE_BITS; bit++) {
        uint8_t mask = 1u;
        mask <<= bit % BYTE_BITS;
        changed[bit / BYTE_BITS] ^= mask;
        refused(test, &label, personseal_kit_view(changed, sizeof changed));
        changed[bit / BYTE_BITS] ^= mask;
    }
    CHECK_EQ_I64(test, personseal_kit_open(&label, personseal_kit_view(changed, sizeof changed)), PERSONSEAL_OK);
}

static void t_cut(ctest_t *test) {
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    core_str_t sealed = personseal_kit_seal(&label, core_str_from_cstr(ada));
    for (size_t length = 0; length < sealed.len; length++) {
        refused(test, &label, (core_str_t){sealed.ptr, length});
        refused(test, &label, (core_str_t){sealed.ptr + sealed.len - length, length});
    }
}

static void t_empty(ctest_t *test) {
    uint8_t sealed[GUARD_BYTES + PERSONSEAL_ADDED_BYTES];
    personseal_room room = {sealed, sizeof sealed, 1};
    personseal_key key = {personseal_kit_key, personseal_kit_nonce};
    personseal_label label = personseal_kit_label(PERSONSEAL_NAME);
    CHECK_EQ_I64(test, personseal_seal(key, &label, (core_str_t){ada, 0}, &room), PERSONSEAL_E_LENGTH);
    CHECK_EQ_U64(test, room.length, 0);
    CHECK_EQ_I64(test, personseal_seal(key, &label, (core_str_t){ada, 1}, &room), PERSONSEAL_OK);
    CHECK_EQ_U64(test, room.length, 1u + PERSONSEAL_ADDED_BYTES);
}

static void t_room(ctest_t *test) {
    uint8_t sealed[sizeof ada - 1u + PERSONSEAL_ADDED_BYTES + GUARD_BYTES];
    uint8_t text[sizeof ada - 1u + GUARD_BYTES];
    personseal_key key = {personseal_kit_key, personseal_kit_nonce};
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    personseal_room outer = {sealed, sizeof sealed - GUARD_BYTES - 1u, 0};
    personseal_room inner = {text, sizeof text - GUARD_BYTES - 1u, 0};
    memset(sealed, GUARD, sizeof sealed);
    memset(text, GUARD, sizeof text);
    CHECK_EQ_I64(test, personseal_seal(key, &label, core_str_from_cstr(ada), &outer), PERSONSEAL_E_ROOM);
    CHECK_EQ_U64(test, sealed[0], GUARD);
    outer.capacity++;
    CHECK_EQ_I64(test, personseal_seal(key, &label, core_str_from_cstr(ada), &outer), PERSONSEAL_OK);
    CHECK_EQ_I64(test, personseal_open(key.bytes, &label, personseal_kit_view(sealed, outer.length), &inner), PERSONSEAL_E_ROOM);
    CHECK_EQ_U64(test, text[0], GUARD);
    inner.capacity++;
    CHECK_EQ_I64(test, personseal_open(key.bytes, &label, personseal_kit_view(sealed, outer.length), &inner), PERSONSEAL_OK);
    for (size_t place = 0; place < GUARD_BYTES; place++) {
        CHECK(test, sealed[outer.capacity + place] == GUARD && text[inner.capacity + place] == GUARD);
    }
}

static void t_wrong_labels(ctest_t *test) {
    const personseal_label labels[] = {
        {.key_number = 1, .key_sort = 0, .key_version = 1, .text_sort = 1},
        {.key_number = 1, .key_sort = 4, .key_version = 1, .text_sort = 1},
        {.key_number = 1, .key_sort = 1, .key_version = 0, .text_sort = 1},
        {.key_number = 1, .key_sort = 1, .key_version = 1, .text_sort = 0},
        {.key_number = 1, .key_sort = 1, .key_version = 1, .text_sort = PERSONSEAL_TEXT_SORTS + 1},
    };
    for (size_t index = 0; index < sizeof labels / sizeof labels[0]; index++) {
        CHECK(test, personseal_kit_seal(&labels[index], core_str_from_cstr(ada)).ptr == NULL);
        CHECK_EQ_I64(test, personseal_kit_open(&labels[index], core_str_from_cstr(ada)), PERSONSEAL_E_ARG);
    }
    CHECK_EQ_I64(test, personseal_kit_open(NULL, core_str_from_cstr(ada)), PERSONSEAL_E_ARG);
}

static void t_nothing_given(ctest_t *test) {
    uint8_t bytes[PERSONSEAL_ADDRESS_MOST];
    personseal_room room = {bytes, sizeof bytes, 0};
    personseal_room nowhere = {NULL, sizeof bytes, 0};
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    personseal_key key = {personseal_kit_key, personseal_kit_nonce};
    core_str_t text = core_str_from_cstr(ada);
    CHECK_EQ_I64(test, personseal_seal((personseal_key){NULL, key.nonce}, &label, text, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal((personseal_key){key.bytes, NULL}, &label, text, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal(key, &label, (core_str_t){NULL, 1}, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal(key, &label, text, &nowhere), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal(key, &label, text, NULL), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_open(NULL, &label, text, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_open(key.bytes, &label, (core_str_t){NULL, 1}, &room), PERSONSEAL_E_ARG);
}

static void t_one_place_for_both(ctest_t *test) {
    uint8_t bytes[sizeof ada + 2u * PERSONSEAL_ADDED_BYTES];
    size_t length = sizeof ada - 1u;
    personseal_label label = personseal_kit_label(PERSONSEAL_ADDRESS);
    personseal_key key = {personseal_kit_key, personseal_kit_nonce};
    personseal_room room = {bytes + length, length + PERSONSEAL_ADDED_BYTES, 0};
    memcpy(bytes, ada, length);
    CHECK_EQ_I64(test, personseal_seal(key, &label, personseal_kit_view(bytes, length + 1u), &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal(key, &label, personseal_kit_view(bytes + length, 1), &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_seal(key, &label, personseal_kit_view(bytes, length), &room), PERSONSEAL_OK);
    CHECK_EQ_I64(test, personseal_open(key.bytes, &label, personseal_kit_view(room.bytes, room.length), &room), PERSONSEAL_E_ARG);
}

CTEST_SUITE("personseal_text", {"the_longest_text_of_each_sort_is_sealed_and_one_more_is_refused", t_the_longest},
            {"a_text_longer_than_its_sort_is_damaged", t_longer_than_its_sort},
            {"a_text_of_one_sort_does_not_open_as_another", t_each_sort_as_itself},
            {"another_person_sort_of_key_or_version_is_refused", t_another_label},
            {"another_key_is_refused", t_another_key}, {"every_bit_of_a_sealed_text_counts", t_every_bit},
            {"a_text_that_is_cut_is_refused", t_cut}, {"an_empty_text_is_not_sealed", t_empty},
            {"nothing_is_written_outside_of_the_room", t_room}, {"a_label_that_names_nothing_is_refused", t_wrong_labels},
            {"nothing_given_is_refused", t_nothing_given},
            {"text_and_result_may_not_share_their_place", t_one_place_for_both})

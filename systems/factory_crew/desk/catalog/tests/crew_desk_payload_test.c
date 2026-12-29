#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/desk/catalog/tests/crew_desk_kit.h"

enum { CHOICES = 13, SPARE_BYTES = 27, LENGTHS = 3, REFERENCES = 15 };

static const char sentence[] = "Please ask the red fox why the night train to the north stands still, "
                               "and tell nobody but me what it says about it.";

static unsigned char payload[CREW_DESK_LARGEST + sizeof sentence];

typedef struct crew_desk_part {
    const ev_entry *entry;
    const ev_field *fields;
    uint16_t field_count;
    uint32_t start;
} crew_desk_part;

typedef uint32_t (*crew_desk_look)(ctest_t *test, const crew_desk_part *part, const ev_field *field);

static const ev_entry *own(uint16_t index) {
    return crew_desk_catalog.entries[index];
}

static uint32_t look_at_part(ctest_t *test, const crew_desk_part *part, crew_desk_look look) {
    uint32_t seen = 0;
    for (uint16_t place = 0; place < part->field_count; place++) seen += look(test, part, &part->fields[place]);
    return seen;
}

static uint32_t look_at_all(ctest_t *test, crew_desk_look look) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < CREW_DESK_OWN_ENTRIES; index++) {
        const ev_entry *entry = own(index);
        const crew_desk_part fixed = {entry, entry->fields, entry->field_count, 0};
        const crew_desk_part last = {entry, entry->tail_fields, entry->tail_field_count,
                                     evcat_payload_max(entry) - entry->tail_record_bytes};
        seen += look_at_part(test, &fixed, look) + look_at_part(test, &last, look);
    }
    return seen;
}

static void t_the_smallest_and_the_largest_record_are_valid(ctest_t *test) {
    for (uint16_t index = 0; index < CREW_DESK_OWN_ENTRIES; index++) {
        uint32_t least = crew_desk_sample(own(index), false, payload);
        CHECK_EQ_I64(test, crew_desk_verdict(own(index), payload, least), EVCAT_VALID);
        CHECK_EQ_I64(test, crew_desk_verdict(own(index), payload, own(index)->fixed_bytes - 1u), EVCAT_SHORT);
        uint32_t most = crew_desk_sample(own(index), true, payload);
        CHECK_EQ_U64(test, most, evcat_payload_max(own(index)));
        CHECK_EQ_I64(test, crew_desk_verdict(own(index), payload, most), EVCAT_VALID);
        CHECK_EQ_I64(test, crew_desk_verdict(own(index), payload, most + 1u), EVCAT_LONG);
    }
}

static uint32_t spare_is_zero(ctest_t *test, const crew_desk_part *part, const ev_field *field) {
    if (field->role != EV_RESERVED) return 0;
    for (uint32_t byte = 0; byte < field->count; byte++) {
        uint32_t length = crew_desk_sample(part->entry, true, payload);
        payload[part->start + field->offset + byte] = 1;
        CHECK_EQ_I64(test, crew_desk_verdict(part->entry, payload, length), EVCAT_NOT_ZERO);
    }
    return field->count;
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    CHECK_EQ_U64(test, look_at_all(test, spare_is_zero), SPARE_BYTES);
}

static void expect_refused(ctest_t *test, const crew_desk_part *part, const ev_field *field, uint64_t value) {
    uint32_t length = crew_desk_sample(part->entry, true, payload);
    crew_desk_put(payload + part->start, field, value);
    CHECK_EQ_I64(test, evcat_values(part->entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static uint32_t choice_has_bounds(ctest_t *test, const crew_desk_part *part, const ev_field *field) {
    if (field->scalar != EV_U8 || field->count > 1 || field->role == EV_RESERVED) return 0;
    CHECK(test, field->bounded);
    CHECK(test, field->high < UINT8_MAX || strcmp(field->name, "words_seal") == 0);
    if (field->low > 0) expect_refused(test, part, field, 0);
    if (field->high < UINT8_MAX) expect_refused(test, part, field, (uint64_t)field->high + 1u);
    return 1;
}

static void t_every_choice_has_bounds(ctest_t *test) {
    CHECK_EQ_U64(test, look_at_all(test, choice_has_bounds), CHOICES);
}

static uint32_t length_has_bounds(ctest_t *test, const crew_desk_part *part, const ev_field *field) {
    const bool answer = part->entry == &crew_chat_answered_entry;
    if (strcmp(field->name, "words_bytes") != 0) return 0;
    CHECK_EQ_I64(test, field->low, answer ? 1 : 0);
    if (answer) expect_refused(test, part, field, 0);
    expect_refused(test, part, field, (part->entry == &crew_chat_said_entry ? 4096u : 16384u) + 40u + 1u);
    return 1;
}

static void t_a_text_has_a_length_that_can_be(ctest_t *test) {
    CHECK_EQ_U64(test, look_at_all(test, length_has_bounds), LENGTHS);
}

static evcat_validity verdict_of_said(uint32_t words, uint8_t pictures) {
    crew_chat_said said = {.talk = 3, .person = 2, .words_bytes = words, .pictures = pictures};
    if (words > 0) memset(said.words_digest, 7, sizeof said.words_digest);
    memcpy(payload, &said, sizeof said);
    memset(payload + sizeof said, 9, pictures * sizeof(crew_chat_picture));
    return crew_desk_verdict(&crew_chat_said_entry, payload, (uint32_t)(sizeof said + pictures * sizeof(crew_chat_picture)));
}

static void t_a_message_is_words_or_a_picture_or_both(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of_said(12, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_said(12, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_said(0, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_said(0, CREW_CHAT_PICTURES_MOST), EVCAT_VALID);
}

static evcat_validity verdict_of_piece(uint32_t words, uint8_t pictures) {
    const crew_chat_answer_wanted wanted = {.talk = 3, .said = 5, .entries = 1, .attempt = 1};
    crew_chat_piece piece = {.words_bytes = words, .by_whom = CREW_CHAT_BY_PERSON, .pictures = pictures};
    if (words > 0) memset(piece.words_digest, 7, sizeof piece.words_digest);
    memcpy(payload, &wanted, sizeof wanted);
    memcpy(payload + sizeof wanted, &piece, sizeof piece);
    return crew_desk_verdict(&crew_chat_answer_wanted_entry, payload, sizeof wanted + sizeof piece);
}

static void t_a_picture_alone_can_be_answered(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of_piece(12, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_piece(12, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_piece(0, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_piece(0, CREW_CHAT_PICTURES_MOST), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict_of_piece(0, CREW_CHAT_PICTURES_MOST + 1), EVCAT_OUT_OF_RANGE);
}

static bool may_be_none(const ev_field *field) {
    return strcmp(field->name, "item") == 0 || strcmp(field->name, "run") == 0;
}

static uint32_t reference_is_a_number(ctest_t *test, const crew_desk_part *part, const ev_field *field) {
    if (field->scalar != EV_U64) return 0;
    if (field->low > 0) {
        expect_refused(test, part, field, 0);
    } else {
        CHECK(test, may_be_none(field));
    }
    expect_refused(test, part, field, (uint64_t)INT64_MAX + 1u);
    return field->low > 0;
}

static void t_an_event_names_its_talk_and_its_person(ctest_t *test) {
    CHECK_EQ_U64(test, look_at_all(test, reference_is_a_number), REFERENCES);
}

static void expect_counted(ctest_t *test, const ev_entry *entry, const ev_field *count) {
    for (uint32_t told = (uint32_t)count->low; told <= (uint32_t)count->high; told++) {
        (void)crew_desk_sample(entry, true, payload);
        crew_desk_put(payload, count, told);
        uint32_t length = entry->fixed_bytes + told * entry->tail_record_bytes;
        CHECK_EQ_I64(test, crew_desk_verdict(entry, payload, length), EVCAT_VALID);
        CHECK(test, crew_desk_verdict(entry, payload, length + entry->tail_record_bytes) != EVCAT_VALID);
        CHECK(test, crew_desk_verdict(entry, payload, length + 1u) != EVCAT_VALID);
        CHECK(test, crew_desk_verdict(entry, payload, length - 1u) != EVCAT_VALID);
        CHECK(test, crew_desk_verdict(entry, payload, length - entry->tail_record_bytes) != EVCAT_VALID);
    }
}

static void t_a_length_that_does_not_fit_is_refused(ctest_t *test) {
    expect_counted(test, &crew_chat_said_entry, &crew_chat_said_entry.fields[5]);
    expect_counted(test, &crew_chat_answer_wanted_entry, &crew_chat_answer_wanted_entry.fields[3]);
}

static void expect_no_room_for_words(ctest_t *test, const ev_entry *entry, bool most) {
    const uint32_t words = sizeof sentence - 1;
    uint32_t length = crew_desk_sample(entry, most, payload);
    for (uint32_t start = 0; start + words <= length; start++) {
        (void)crew_desk_sample(entry, most, payload);
        memcpy(payload + start, sentence, words);
        CHECK(test, crew_desk_verdict(entry, payload, length) != EVCAT_VALID);
    }
    (void)crew_desk_sample(entry, most, payload);
    memcpy(payload + length, sentence, words);
    CHECK(test, crew_desk_verdict(entry, payload, length + words) != EVCAT_VALID);
}

static uint32_t no_field_is_text(ctest_t *test, const crew_desk_part *part, const ev_field *field) {
    CHECK(test, field->scalar != EV_CHAR && field->role != EV_TAIL_PART);
    CHECK(test, part->entry->tail != EV_TAIL_TEXT);
    return 1;
}

static void t_no_event_holds_the_words(ctest_t *test) {
    CHECK(test, look_at_all(test, no_field_is_text) > 0);
    for (uint16_t index = 0; index < CREW_DESK_OWN_ENTRIES; index++) {
        expect_no_room_for_words(test, own(index), false);
        expect_no_room_for_words(test, own(index), true);
    }
}

CTEST_SUITE("crew_desk_payload",
            {"the_smallest_and_the_largest_record_are_valid", t_the_smallest_and_the_largest_record_are_valid},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"every_choice_has_bounds", t_every_choice_has_bounds},
            {"a_text_has_a_length_that_can_be", t_a_text_has_a_length_that_can_be},
            {"a_message_is_words_or_a_picture_or_both", t_a_message_is_words_or_a_picture_or_both},
            {"a_picture_alone_can_be_answered", t_a_picture_alone_can_be_answered},
            {"an_event_names_its_talk_and_its_person", t_an_event_names_its_talk_and_its_person},
            {"a_length_that_does_not_fit_is_refused", t_a_length_that_does_not_fit_is_refused},
            {"no_event_holds_the_words", t_no_event_holds_the_words})

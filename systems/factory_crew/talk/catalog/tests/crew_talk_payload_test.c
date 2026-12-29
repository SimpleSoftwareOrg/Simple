#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/talk/catalog/tests/crew_talk_kit.h"

enum { CHOICES = 12, SPARE_BYTES = 34 };

static unsigned char payload[CREW_TALK_LARGEST + 1];

static const ev_entry *own(uint16_t index) {
    return crew_talk_catalog.entries[index];
}

static void t_the_smallest_and_the_largest_record_are_valid(ctest_t *test) {
    for (uint16_t index = 0; index < CREW_TALK_OWN_ENTRIES; index++) {
        uint32_t least = crew_talk_sample(own(index), false, payload);
        CHECK_EQ_I64(test, crew_talk_verdict(own(index), payload, least), EVCAT_VALID);
        CHECK_EQ_I64(test, crew_talk_verdict(own(index), payload, own(index)->fixed_bytes - 1u), EVCAT_SHORT);
        CHECK(test, crew_talk_verdict(own(index), payload, least + 1u) != EVCAT_VALID);
        uint32_t most = crew_talk_sample(own(index), true, payload);
        CHECK_EQ_U64(test, most, evcat_payload_max(own(index)));
        CHECK_EQ_I64(test, crew_talk_verdict(own(index), payload, most), EVCAT_VALID);
        CHECK(test, crew_talk_verdict(own(index), payload, most - 1u) != EVCAT_VALID);
        CHECK_EQ_I64(test, crew_talk_verdict(own(index), payload, most + 1u), EVCAT_LONG);
    }
}

static uint32_t expect_spare_is_zero(ctest_t *test, const ev_entry *entry, const ev_field *field) {
    if (field->role != EV_RESERVED) return 0;
    for (uint32_t byte = 0; byte < field->count; byte++) {
        uint32_t length = crew_talk_sample(entry, true, payload);
        payload[field->offset + byte] = 1;
        CHECK_EQ_I64(test, crew_talk_verdict(entry, payload, length), EVCAT_NOT_ZERO);
    }
    return field->count;
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < CREW_TALK_OWN_ENTRIES; index++) {
        for (uint16_t place = 0; place < own(index)->field_count; place++) {
            seen += expect_spare_is_zero(test, own(index), &own(index)->fields[place]);
        }
    }
    CHECK_EQ_U64(test, seen, SPARE_BYTES);
}

static void expect_refused(ctest_t *test, const ev_entry *entry, const ev_field *field, uint64_t value) {
    (void)crew_talk_sample(entry, true, payload);
    crew_talk_put(payload, field, value);
    CHECK_EQ_I64(test, evcat_values(entry, payload, entry->fixed_bytes), EVCAT_OUT_OF_RANGE);
}

static void expect_bounds(ctest_t *test, const ev_entry *entry, const ev_field *field) {
    CHECK(test, field->bounded);
    CHECK(test, field->low >= 0 && field->low <= field->high);
    CHECK(test, field->high < UINT8_MAX || strstr(field->name, "_seal") != NULL);
    if (field->low > 0) expect_refused(test, entry, field, 0);
    if (field->high < UINT8_MAX) expect_refused(test, entry, field, (uint64_t)field->high + 1u);
}

static void t_every_choice_has_bounds(ctest_t *test) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < CREW_TALK_OWN_ENTRIES; index++) {
        for (uint16_t place = 0; place < own(index)->field_count; place++) {
            const ev_field *field = &own(index)->fields[place];
            if (!crew_talk_is_choice(field)) continue;
            expect_bounds(test, own(index), field);
            seen++;
        }
    }
    CHECK_EQ_U64(test, seen, CHOICES);
}

static void t_the_longest_text_fits(ctest_t *test) {
    uint32_t length = crew_talk_sample(&crew_talk_said_entry, true, payload);
    CHECK_EQ_U64(test, length, 48 + 4096);
    CHECK_EQ_I64(test, crew_talk_verdict(&crew_talk_said_entry, payload, length), EVCAT_VALID);
    const uint16_t longer = 4097;
    memcpy(payload + offsetof(crew_talk_said, text_bytes), &longer, sizeof longer);
    CHECK_EQ_I64(test, evcat_values(&crew_talk_said_entry, payload, sizeof(crew_talk_said)), EVCAT_OUT_OF_RANGE);
}

static void t_a_message_names_its_run_and_has_a_text(ctest_t *test) {
    crew_talk_said said = {.text_bytes = 1, .kind = CREW_TALK_FINDING};
    CHECK_EQ_I64(test, evcat_values(&crew_talk_said_entry, (const unsigned char *)&said, sizeof said), EVCAT_OUT_OF_RANGE);
    said.from_run = 1;
    CHECK_EQ_I64(test, evcat_values(&crew_talk_said_entry, (const unsigned char *)&said, sizeof said), EVCAT_VALID);
    said.text_bytes = 0;
    CHECK_EQ_I64(test, evcat_values(&crew_talk_said_entry, (const unsigned char *)&said, sizeof said), EVCAT_OUT_OF_RANGE);
}

static void t_a_call_leaves_no_word_of_its_content(ctest_t *test) {
    uint32_t length = crew_talk_sample(&crew_tool_called_entry, true, payload);
    CHECK_EQ_U64(test, length, sizeof(crew_tool_called));
    payload[length] = 'x';
    CHECK_EQ_I64(test, crew_talk_verdict(&crew_tool_called_entry, payload, length + 1u), EVCAT_LONG);
}

CTEST_SUITE("crew_talk_payload",
            {"the_smallest_and_the_largest_record_are_valid", t_the_smallest_and_the_largest_record_are_valid},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"every_choice_has_bounds", t_every_choice_has_bounds},
            {"the_longest_text_fits", t_the_longest_text_fits},
            {"a_message_names_its_run_and_has_a_text", t_a_message_names_its_run_and_has_a_text},
            {"a_call_leaves_no_word_of_its_content", t_a_call_leaves_no_word_of_its_content})

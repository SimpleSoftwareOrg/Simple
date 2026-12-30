#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/face/face.h"

static const char *state_where;

static face_fault state_fault(face_state second) {
    const face_state rows[] = {{.word = "late", .shown = "Late", .tone = FACE_NEEDED}, second};
    const face_states states = {.rows = rows, .count = 2};
    state_where = "nowhere";
    return face_states_check(&states, &state_where);
}

static void t_a_word_gives_what_is_shown_and_its_tone(ctest_t *test) {
    static const face_state rows[] = {{.word = "late", .shown = "Late", .tone = FACE_NEEDED}, {.word = "paid", .shown = "Paid", .tone = FACE_NORMAL}};
    const face_states states = {.rows = rows, .count = 2};
    CHECK(test, face_state_of(&states, core_str_from_cstr("paid")) == &rows[1]);
    CHECK(test, face_state_of(&states, core_str_from_cstr("pai")) == NULL);
    CHECK(test, face_state_of(&states, core_str_from_cstr("Paid")) == NULL);
    CHECK(test, face_state_of(NULL, core_str_from_cstr("paid")) == NULL);
}

static void t_a_tone_is_one_of_five(ctest_t *test) {
    for (uint8_t tone = 0; tone < 8; tone++) {
        face_fault fault = state_fault((face_state){.word = "paid", .shown = "Paid", .tone = tone});
        CHECK_EQ_U64(test, fault, tone >= 1 && tone <= 5 ? FACE_SOUND : FACE_STATE_BROKEN);
    }
    CHECK_EQ_STR(test, state_where, "paid");
}

static void t_a_word_stands_once(ctest_t *test) {
    CHECK_EQ_U64(test, state_fault((face_state){.word = "late", .shown = "Too late", .tone = FACE_BROKEN}), FACE_STATE_TWICE);
    CHECK_EQ_STR(test, state_where, "late");
}

static void t_what_is_shown_has_one_tone(ctest_t *test) {
    CHECK_EQ_U64(test, state_fault((face_state){.word = "overdue", .shown = "Late", .tone = FACE_BROKEN}), FACE_STATE_TONES);
    CHECK_EQ_U64(test, state_fault((face_state){.word = "overdue", .shown = "Late", .tone = FACE_NEEDED}), FACE_SOUND);
}

static void t_a_word_is_a_name_and_what_is_shown_has_one_to_40_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, state_fault((face_state){.word = "Not paid", .shown = "Not paid", .tone = 1}), FACE_STATE_BROKEN);
    CHECK_EQ_U64(test, state_fault((face_state){.word = "paid", .shown = "", .tone = 1}), FACE_STATE_BROKEN);
    CHECK_EQ_U64(test, state_fault((face_state){.word = "paid", .shown = "\xC3", .tone = 1}), FACE_STATE_BROKEN);
    CHECK_EQ_U64(test, state_fault((face_state){.word = "paid", .shown = "Forty letters are the most a state shows", .tone = 1}), FACE_SOUND);
    CHECK_EQ_U64(test, state_fault((face_state){.word = "paid", .shown = "Forty letters are the most a state shows.", .tone = 1}), FACE_STATE_BROKEN);
}

static void t_no_table_is_not_sound(ctest_t *test) {
    const face_states none = {.rows = NULL, .count = 1};
    CHECK_EQ_U64(test, face_states_check(NULL, &state_where), FACE_STATE_BROKEN);
    CHECK_EQ_U64(test, face_states_check(&none, &state_where), FACE_STATE_BROKEN);
}

CTEST_SUITE("face_state", {"a_word_gives_what_is_shown_and_its_tone", t_a_word_gives_what_is_shown_and_its_tone},
            {"a_tone_is_one_of_five", t_a_tone_is_one_of_five}, {"a_word_stands_once", t_a_word_stands_once},
            {"what_is_shown_has_one_tone", t_what_is_shown_has_one_tone},
            {"a_word_is_a_name_and_what_is_shown_has_one_to_40_bytes", t_a_word_is_a_name_and_what_is_shown_has_one_to_40_bytes},
            {"no_table_is_not_sound", t_no_table_is_not_sound})

#include <stdio.h>
#include <string.h>

#include "apps/club/face/deeds_all.h"
#include "apps/club/face/tests/deeds_levels.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_needs.h"
#include "systems/front/system/front_table.h"

enum { DEEDS_NAME_BYTES = 64, DEEDS_ACTIONS_MAX = 512, DEEDS_NEVER = 25 };

static char deeds_names[DEEDS_ACTIONS_MAX][DEEDS_NAME_BYTES];
static face_deed_action deeds_actions[DEEDS_ACTIONS_MAX];
static face_deed deeds_moved[CLUB_DEEDS_REST];

static face_deed_facts deeds_facts(ctest_t *test) {
    size_t count = 0;
    CHECK(test, front_table.action_count <= DEEDS_ACTIONS_MAX);
    for (uint16_t index = 0; index < front_table.action_count && index < DEEDS_ACTIONS_MAX; index++) {
        const declare_action *action = &front_table.actions[index];
        (void)snprintf(deeds_names[index], DEEDS_NAME_BYTES, "%s.%s", action->family, action->name);
        const may_need *need = may_need_of(&front_needs, core_str_from_cstr(deeds_names[index]));
        CHECK(test, need != NULL);
        deeds_actions[index] = (face_deed_action){.name = deeds_names[index], .writes = need == NULL || need->writes != 0};
        count++;
    }
    return (face_deed_facts){.actions = deeds_actions, .action_count = count, .exact = club_deeds_exact, .exact_count = CLUB_DEEDS_EXACT};
}

static void t_every_changing_action_has_one_sound_row(ctest_t *test) {
    face_deed_facts facts = deeds_facts(test);
    face_deed_fault fault = {.action = "", .says = ""};
    face_deed_rc code = face_deeds_check(&club_deeds, &facts, &fault);
    CHECK_EQ_STR(test, fault.action, "");
    CHECK_EQ_STR(test, fault.says, "");
    CHECK_EQ_U64(test, code, FACE_DEED_SOUND);
}

static void t_a_row_moved_to_a_file_of_its_family_changes_nothing(ctest_t *test) {
    static const face_deed *const parts[] = {deeds_moved, &deeds_moved[CLUB_DEEDS_REST - 1]};
    static const size_t counts[] = {CLUB_DEEDS_REST - 1, 1};
    face_deeds moved = {.parts = parts, .part_counts = counts, .part_count = 2};
    face_deed_facts facts = deeds_facts(test);
    face_deed_fault fault = {0};
    memcpy(deeds_moved, club_deeds_rest, sizeof deeds_moved);
    CHECK_EQ_U64(test, face_deeds_check(&moved, &facts, &fault), FACE_DEED_SOUND);
    moved.part_count = 1;
    CHECK_EQ_U64(test, face_deeds_check(&moved, &facts, &fault), FACE_DEED_NO_ROW);
    moved.part_count = 2;
    deeds_moved[0] = club_deeds_rest[CLUB_DEEDS_REST - 1];
    CHECK_EQ_U64(test, face_deeds_check(&moved, &facts, &fault), FACE_DEED_NO_ROW);
    deeds_moved[0] = club_deeds_rest[0];
    deeds_moved[1] = club_deeds_rest[0];
    CHECK_EQ_U64(test, face_deeds_check(&moved, &facts, &fault), FACE_DEED_NO_ROW);
    deeds_moved[1] = club_deeds_rest[1];
    facts.action_count = 0;
    CHECK_EQ_U64(test, face_deeds_check(&moved, &facts, &fault), FACE_DEED_NOT_A_CHANGE);
}

static void t_an_action_in_two_files_is_refused(ctest_t *test) {
    static const face_deed *const parts[] = {club_deeds_rest, club_deeds_rest};
    static const size_t counts[] = {CLUB_DEEDS_REST, 1};
    face_deeds twice = {.parts = parts, .part_counts = counts, .part_count = 2};
    face_deed_facts facts = deeds_facts(test);
    face_deed_fault fault = {0};
    CHECK_EQ_U64(test, face_deeds_check(&twice, &facts, &fault), FACE_DEED_TWO_ROWS);
    CHECK_EQ_STR(test, fault.action, club_deeds_rest[0].action);
}

static void t_the_danger_of_each_action_is_the_one_written_here(ctest_t *test) {
    size_t rows = 0;
    size_t never = 0;
    for (size_t part = 0; part < club_deeds.part_count; part++) rows += club_deeds.part_counts[part];
    CHECK_EQ_U64(test, rows, sizeof deeds_levels / sizeof *deeds_levels);
    for (size_t index = 0; index < sizeof deeds_levels / sizeof *deeds_levels; index++) {
        const face_deed *deed = face_deed_named(&club_deeds, deeds_levels[index].action);
        CHECK(test, deed != NULL);
        if (deed == NULL) continue;
        CHECK_EQ_U64(test, deed->danger, deeds_levels[index].danger);
        if (deed->danger == FACE_NOT_OFFERED) never++;
    }
    CHECK_EQ_U64(test, never, DEEDS_NEVER);
}

static void t_the_state_before_is_a_read(ctest_t *test) {
    for (size_t index = 0; index < CLUB_DEEDS_REST; index++) {
        const char *read = club_deeds_rest[index].proof_read;
        if (read == NULL) continue;
        const may_need *need = may_need_of(&front_needs, core_str_from_cstr(read));
        CHECK(test, need != NULL && need->writes == 0);
        if (need == NULL || need->writes != 0) CHECK_EQ_STR(test, club_deeds_rest[index].action, read);
    }
}

static bool deeds_ask_is_whole(const char *ask) {
    size_t bytes = strlen(ask);
    if (strncmp(ask, "To ", 3) != 0 || strstr(ask, ", ask Claude: \"") == NULL) return false;
    if (strstr(ask, "...") != NULL || strstr(ask, "\xe2\x80\xa6") != NULL) return false;
    return ask[bytes - 1] == '"' && (ask[bytes - 2] == '.' || ask[bytes - 2] == '?');
}

static void t_without_a_button_a_whole_sentence_says_how_to_ask(ctest_t *test) {
    for (size_t index = 0; index < CLUB_DEEDS_REST; index++) {
        const face_deed *deed = &club_deeds_rest[index];
        if (deed->danger == FACE_NOT_OFFERED || deed->served != 0) continue;
        CHECK(test, deeds_ask_is_whole(deed->ask));
        if (!deeds_ask_is_whole(deed->ask)) CHECK_EQ_STR(test, deed->ask, deed->action);
    }
}

CTEST_SUITE("deeds_all", {"every_changing_action_has_one_sound_row", t_every_changing_action_has_one_sound_row},
            {"a_row_moved_to_a_file_of_its_family_changes_nothing", t_a_row_moved_to_a_file_of_its_family_changes_nothing},
            {"an_action_in_two_files_is_refused", t_an_action_in_two_files_is_refused},
            {"the_danger_of_each_action_is_the_one_written_here", t_the_danger_of_each_action_is_the_one_written_here},
            {"the_state_before_is_a_read", t_the_state_before_is_a_read},
            {"without_a_button_a_whole_sentence_says_how_to_ask", t_without_a_button_a_whole_sentence_says_how_to_ask})

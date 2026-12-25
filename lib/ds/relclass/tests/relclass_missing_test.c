#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relclass/relclass.h"
#include "lib/ds/relclass/tests/relclass_kit.h"

static const relclass_digest g_no_digest = {.bytes = {0}};
static relclass_kit g_kit;

static void gives(ctest_t *test, relclass_letter letter, uint32_t reasons) {
    relclass_answer answer = relclass_judge(&g_kit.facts);
    CHECK_EQ_U64(test, answer.letter, letter);
    CHECK_EQ_U64(test, answer.reasons, reasons);
    CHECK(test, !answer.decides);
    relclass_kit_fill(&g_kit);
}

static void t_an_unknown_program_is_never_a(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.before = g_no_digest;
    gives(test, RELCLASS_C, RELCLASS_PROGRAM_NOT_KNOWN);
    g_kit.facts.after = g_no_digest;
    gives(test, RELCLASS_C, RELCLASS_PROGRAM_NOT_KNOWN);
    g_kit.facts.before = g_no_digest;
    g_kit.facts.after = g_no_digest;
    gives(test, RELCLASS_C, RELCLASS_PROGRAM_NOT_KNOWN);
}

static void t_unknown_folders_are_d(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.folders.known = false;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN);
    g_kit.facts.folders.count = 1;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN);
    g_kit.folders[1].known = false;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN);
    g_kit.folders[1].marks = RELCLASS_MARKS_ALL + 1;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN);
    g_kit.folders[1] = (relclass_folder){RELCLASS_PAYMENT, false};
    gives(test, RELCLASS_D, RELCLASS_PAYMENT | RELCLASS_FOLDERS_NOT_KNOWN);
}

static void t_the_same_program_with_unknown_folders_is_d(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.after = g_kit.facts.before;
    g_kit.facts.folders.known = false;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_SAME_PROGRAM);
    g_kit.facts.after = g_kit.facts.before;
    g_kit.facts.folders.count = 1;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_SAME_PROGRAM);
    g_kit.facts.after = g_kit.facts.before;
    g_kit.folders[1].known = false;
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_SAME_PROGRAM);
    g_kit.facts.after = g_kit.facts.before;
    g_kit.facts.folders = (relclass_folders){.rows = NULL};
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_SAME_PROGRAM);
}

static void t_another_program_without_a_changed_folder_is_d(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.folders = (relclass_folders){.rows = NULL, .known = true};
    gives(test, RELCLASS_D, RELCLASS_FOLDERS_NOT_KNOWN);
}

static void t_unknown_handlers_are_c(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.handlers.known = false;
    gives(test, RELCLASS_C, RELCLASS_HANDLERS_NOT_KNOWN);
    g_kit.facts.handlers.count = 1;
    gives(test, RELCLASS_C, RELCLASS_HANDLERS_NOT_KNOWN);
    g_kit.handlers[1].known = false;
    gives(test, RELCLASS_C, RELCLASS_HANDLERS_NOT_KNOWN);
    g_kit.facts.handlers = (relclass_handlers){.rows = NULL};
    gives(test, RELCLASS_C, RELCLASS_HANDLERS_NOT_KNOWN);
}

static void t_another_program_without_a_changed_handler_is_never_a(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.handlers = (relclass_handlers){.rows = NULL, .known = true};
    gives(test, RELCLASS_C, RELCLASS_NO_HANDLER);
}

static void t_unknown_kinds_are_d(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.kinds.known = false;
    gives(test, RELCLASS_D, RELCLASS_KINDS_NOT_KNOWN);
}

static void t_an_unknown_check_is_d(ctest_t *test) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.result = RELCLASS_RESULT_NONE;
    gives(test, RELCLASS_D, RELCLASS_CHECK_NOT_KNOWN);
    g_kit.facts.result = (relclass_result)9;
    gives(test, RELCLASS_D, RELCLASS_CHECK_NOT_KNOWN);
    g_kit.facts.result = RELCLASS_RESULT_NONE;
    g_kit.facts.state = RELCLASS_STATE_PROVEN;
    gives(test, RELCLASS_D, RELCLASS_CHECK_NOT_KNOWN | RELCLASS_SWITCH_CLOSED);
}

static void t_nothing_known_is_d(ctest_t *test) {
    g_kit.facts = (relclass_facts){.state = RELCLASS_STATE_NOT_KNOWN};
    gives(test, RELCLASS_D,
          RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_KINDS_NOT_KNOWN | RELCLASS_PROGRAM_NOT_KNOWN | RELCLASS_HANDLERS_NOT_KNOWN |
              RELCLASS_CHECK_NOT_KNOWN | RELCLASS_SWITCH_NOT_KNOWN);
}

CTEST_SUITE("relclass_missing",
            {"an_unknown_program_is_never_a", t_an_unknown_program_is_never_a},
            {"unknown_folders_are_d", t_unknown_folders_are_d},
            {"the_same_program_with_unknown_folders_is_d", t_the_same_program_with_unknown_folders_is_d},
            {"another_program_without_a_changed_folder_is_d", t_another_program_without_a_changed_folder_is_d},
            {"unknown_handlers_are_c", t_unknown_handlers_are_c},
            {"another_program_without_a_changed_handler_is_never_a", t_another_program_without_a_changed_handler_is_never_a},
            {"unknown_kinds_are_d", t_unknown_kinds_are_d},
            {"an_unknown_check_is_d", t_an_unknown_check_is_d},
            {"nothing_known_is_d", t_nothing_known_is_d})

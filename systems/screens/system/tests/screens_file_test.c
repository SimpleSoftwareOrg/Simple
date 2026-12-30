#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_formkit.h"
#include "systems/screens/system/screens_file.h"
#include "systems/screens/system/screens_states.h"
#include "systems/screens/system/screens_system.h"

enum { FILE_TABLE_BYTES = 1048576, FILE_SPARE_BYTES = 512 };

static _Alignas(8) unsigned char table_memory[FILE_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[sizeof(screens_states) + FILE_SPARE_BYTES];

static const evgraft_forms screens_forms = {.linked = &screens_system, .filed = &screens_file_system,
                                    .table_mem = table_memory, .table_bytes = sizeof table_memory,
                                    .state_mem = state_memory, .state_bytes = sizeof state_memory};

static void t_the_linked_and_the_file_form_differ_in_their_states_alone(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_tables(&screens_forms), "same");
}

static void t_the_file_form_starts_in_memory_that_it_is_given(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_start(&screens_forms), "same");
}

CTEST_SUITE("screens_file",
            {"the_linked_and_the_file_form_differ_in_their_states_alone", t_the_linked_and_the_file_form_differ_in_their_states_alone},
            {"the_file_form_starts_in_memory_that_it_is_given", t_the_file_form_starts_in_memory_that_it_is_given})

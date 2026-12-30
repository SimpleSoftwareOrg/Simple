#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_formkit.h"
#include "systems/money/system/money_file.h"
#include "systems/money/system/money_states.h"
#include "systems/money/system/money_system.h"

enum { FILE_TABLE_BYTES = 1048576, FILE_SPARE_BYTES = 512 };

static _Alignas(8) unsigned char table_memory[FILE_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[sizeof(money_states) + FILE_SPARE_BYTES];

static const evgraft_forms money_forms = {.linked = &money_system, .filed = &money_file_system,
                                    .table_mem = table_memory, .table_bytes = sizeof table_memory,
                                    .state_mem = state_memory, .state_bytes = sizeof state_memory};

static void t_the_linked_and_the_file_form_differ_in_their_states_alone(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_tables(&money_forms), "same");
}

static void t_the_file_form_starts_in_memory_that_it_is_given(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_start(&money_forms), "same");
}

CTEST_SUITE("money_file",
            {"the_linked_and_the_file_form_differ_in_their_states_alone", t_the_linked_and_the_file_form_differ_in_their_states_alone},
            {"the_file_form_starts_in_memory_that_it_is_given", t_the_file_form_starts_in_memory_that_it_is_given})

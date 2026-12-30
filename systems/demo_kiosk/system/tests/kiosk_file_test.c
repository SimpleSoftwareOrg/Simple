#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_formkit.h"
#include "systems/demo_kiosk/system/kiosk_file.h"
#include "systems/demo_kiosk/system/kiosk_states.h"
#include "systems/demo_kiosk/system/kiosk_system.h"

enum { FILE_TABLE_BYTES = 65536, FILE_SPARE_BYTES = 256 };

static _Alignas(8) unsigned char table_memory[FILE_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[sizeof(kiosk_states) + FILE_SPARE_BYTES];

static const evgraft_forms forms = {.linked = &kiosk_system, .filed = &kiosk_file_system,
                                    .table_mem = table_memory, .table_bytes = sizeof table_memory,
                                    .state_mem = state_memory, .state_bytes = sizeof state_memory};

static void t_the_linked_and_the_file_form_differ_in_their_states_alone(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_tables(&forms), "same");
}

static void t_the_file_form_starts_in_memory_that_it_is_given(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_start(&forms), "same");
}

CTEST_SUITE("kiosk_file",
            {"the_linked_and_the_file_form_differ_in_their_states_alone", t_the_linked_and_the_file_form_differ_in_their_states_alone},
            {"the_file_form_starts_in_memory_that_it_is_given", t_the_file_form_starts_in_memory_that_it_is_given})

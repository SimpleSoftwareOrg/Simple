#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_formkit.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/system/house_file.h"
#include "systems/house/system/house_states.h"
#include "systems/house/system/house_system.h"

enum { FILE_TABLE_BYTES = 262144, FILE_SPARE_BYTES = 256 };

static _Alignas(8) unsigned char table_memory[FILE_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[sizeof(house_states) + FILE_SPARE_BYTES];

static const evgraft_forms house_forms = {.linked = &house_system, .filed = &house_file_system,
                                          .table_mem = table_memory, .table_bytes = sizeof table_memory,
                                          .state_mem = state_memory, .state_bytes = sizeof state_memory};

static void t_the_linked_and_the_file_form_differ_in_their_states_alone(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_tables(&house_forms), "same");
}

static void t_the_file_form_starts_in_memory_that_it_is_given(ctest_t *test) {
    CHECK_EQ_STR(test, evgraft_formkit_start(&house_forms), "same");
}

static void t_the_fate_of_a_file_is_read_from_the_system_that_is_asked(ctest_t *test) {
    static const unsigned char hash[CASES_HASH_BYTES] = {1};
    CHECK(test, house_system.subsystems[HOUSE_CASES_SLOT - 1].instances[HOUSE_CASES_MEDIA_AT].module == &cases_media_module);
    CHECK(test, house_file_system.subsystems[HOUSE_CASES_SLOT - 1].instances[HOUSE_CASES_MEDIA_AT].module == &cases_media_module);
    CHECK_EQ_U64(test, house_media_fate(&house_system, hash), CASES_MEDIA_UNKNOWN);
    CHECK_EQ_U64(test, house_media_fate(&house_file_system, hash), CASES_MEDIA_UNKNOWN);
    CHECK_EQ_U64(test, house_media_fate(NULL, hash), CASES_MEDIA_UNKNOWN);
}

CTEST_SUITE("house_file",
            {"the_linked_and_the_file_form_differ_in_their_states_alone", t_the_linked_and_the_file_form_differ_in_their_states_alone},
            {"the_file_form_starts_in_memory_that_it_is_given", t_the_file_form_starts_in_memory_that_it_is_given},
            {"the_fate_of_a_file_is_read_from_the_system_that_is_asked", t_the_fate_of_a_file_is_read_from_the_system_that_is_asked})

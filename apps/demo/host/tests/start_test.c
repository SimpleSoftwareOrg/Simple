#include <fcntl.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"
#include "lib/io/posix_own/posix_own.h"
#include "lib/drv/rootload/rootload.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { START_WORDS = 4, FOLDER_AND_FILE = 2 };

static int32_t said(char *word, char *folder, const evseat_room *room) {
    static char program[] = "demo_host";
    static char flag[] = "--app-dir";
    const rootload_host host = {.program = program, .rooms = room, .own_folder_allowed = true, .local_allowed = true};
    char *words[START_WORDS] = {program, word, flag, folder};
    return rootload_main(&host, folder == NULL ? 2 : START_WORDS, words);
}

static int32_t started(char *folder, const evseat_room *room) {
    static char word[] = "run";
    return said(word, folder, room);
}

static void t_a_start_without_a_folder_says_how_to_call_it(ctest_t *test) {
    CHECK_EQ_I64(test, started(NULL, demo_rooms), ROOT_EXIT_USAGE);
}

static void t_a_start_without_a_file_that_fits_ends(ctest_t *test) {
    static char missing[] = "/no/such/folder";
    evseat_room small = demo_rooms[0];
    order_kit_file file = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    CHECK_EQ_I64(test, started(missing, demo_rooms), ROOT_EXIT_FAILED);
    small.table_bytes = 0;
    CHECK(test, order_kit_give(file));
    CHECK_EQ_I64(test, started(order_kit_folder, &small), ROOT_EXIT_FAILED);
}

static bool files_left(rlim_t count, struct rlimit *before) {
    int next = open("/dev/null", O_RDONLY);
    struct rlimit least;
    if (next < 0 || close(next) != 0 || getrlimit(RLIMIT_NOFILE, before) != 0) return false;
    least = *before;
    least.rlim_cur = (rlim_t)next + count;
    return setrlimit(RLIMIT_NOFILE, &least) == 0;
}

static void t_what_may_pass_ends_with_a_code_of_its_own(ctest_t *test) {
    struct rlimit before;
    order_kit_file file = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    CHECK(test, order_kit_give(file) && pown_open() && files_left(FOLDER_AND_FILE, &before));
    CHECK_EQ_I64(test, started(order_kit_folder, demo_rooms), ROOT_EXIT_AGAIN);
    CHECK_EQ_I64(test, setrlimit(RLIMIT_NOFILE, &before), 0);
    CHECK_EQ_I64(test, started(order_kit_folder, demo_rooms), ROOT_EXIT_USAGE);
    CHECK(test, order_kit_put("order", "order 1\n", strlen("order 1\n")));
    CHECK_EQ_I64(test, started(order_kit_folder, demo_rooms), ROOT_EXIT_AGAIN);
}

static void t_the_memory_is_closed_before_anything_is_read(ctest_t *test) {
    CHECK_EQ_I64(test, prctl(PR_SET_DUMPABLE, 1UL, 0UL, 0UL, 0UL), 0);
    CHECK_EQ_I64(test, prctl(PR_GET_DUMPABLE), 1);
    CHECK_EQ_I64(test, started(NULL, demo_rooms), ROOT_EXIT_USAGE);
    CHECK_EQ_I64(test, prctl(PR_GET_DUMPABLE), 0);
    CHECK(test, pown_opened());
}

static void t_the_loaded_application_gets_the_other_words(ctest_t *test) {
    order_kit_file file = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    CHECK(test, order_kit_give(file));
    CHECK_EQ_I64(test, started(order_kit_folder, demo_rooms), ROOT_EXIT_USAGE);
}

static void t_a_word_that_it_does_not_know_starts_no_server(ctest_t *test) {
    static char words[][8] = {"status", "states", "fill", "names", "Serve", ""};
    order_kit_file file = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    CHECK(test, order_kit_give(file));
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK_EQ_I64(test, said(words[index], NULL, demo_rooms), ROOT_EXIT_USAGE);
        CHECK_EQ_I64(test, said(words[index], order_kit_folder, demo_rooms), ROOT_EXIT_USAGE);
    }
}

CTEST_SUITE("start", {"a_start_without_a_folder_says_how_to_call_it", t_a_start_without_a_folder_says_how_to_call_it},
            {"a_start_without_a_file_that_fits_ends", t_a_start_without_a_file_that_fits_ends},
            {"what_may_pass_ends_with_a_code_of_its_own", t_what_may_pass_ends_with_a_code_of_its_own},
            {"the_memory_is_closed_before_anything_is_read", t_the_memory_is_closed_before_anything_is_read},
            {"a_word_that_it_does_not_know_starts_no_server", t_a_word_that_it_does_not_know_starts_no_server},
            {"the_loaded_application_gets_the_other_words", t_the_loaded_application_gets_the_other_words})

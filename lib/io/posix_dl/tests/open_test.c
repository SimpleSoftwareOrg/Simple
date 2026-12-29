#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/src/sys.h"
#include "lib/io/posix_dl/tests/dl_kit.h"
#include "lib/io/posix_dl/tests/part.h"

enum { MANY_TIMES = 1000, WARM_TIMES = 50, MANY_NUMBERS = 16 };

static int32_t joined(const pdl_file *file) {
    const part_table *table = file->exported;
    return table == NULL ? -1 : table->join(4, 5);
}

static pdl_result opened(pdl_file *file, dl_kit_part content, dl_kit_part ordered) {
    dl_kit_order asked;
    int32_t source = dl_kit_file(content);
    dl_kit_ask(&asked, source, ordered);
    pdl_result result = pdl_open(file, &asked.order);
    dl_kit_shut(source);
    return result;
}

static void t_the_ordered_file_is_opened_and_called(ctest_t *test) {
    pdl_file file;
    CHECK_EQ_U64(test, opened(&file, dl_kit_add(), dl_kit_add()), PDL_OK);
    CHECK_EQ_I64(test, joined(&file), 9);
    CHECK(test, !dl_kit_shown_to_all("part_shown"));
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    CHECK(test, file.exported == NULL);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_ARG);
}

static void t_another_file_with_the_same_name_is_refused(ctest_t *test) {
    pdl_file file;
    CHECK_EQ_U64(test, opened(&file, dl_kit_times(), dl_kit_add()), PDL_DIGEST);
    CHECK(test, file.handle == NULL && file.exported == NULL);
}

static void t_one_changed_byte_is_refused(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    int32_t source = dl_kit_file(dl_kit_add());
    dl_kit_ask(&asked, source, dl_kit_add());
    asked.digest[PDL_DIGEST_BYTES - 1] ^= 1u;
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_DIGEST);
    dl_kit_ask(&asked, source, dl_kit_add());
    CHECK(test, dl_kit_flip(source, dl_kit_add().size - 1));
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_DIGEST);
    CHECK(test, dl_kit_resize(source, (size_t)PDL_FILE_MAX + 1));
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_SIZE);
    dl_kit_shut(source);
}

static void t_a_shortened_file_is_refused(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    int32_t source = dl_kit_file(dl_kit_add());
    dl_kit_ask(&asked, source, dl_kit_add());
    CHECK(test, dl_kit_resize(source, dl_kit_add().size - 1));
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_DIGEST);
    CHECK(test, dl_kit_resize(source, 0));
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_SIZE);
    CHECK(test, file.handle == NULL && file.exported == NULL);
    dl_kit_shut(source);
}

static void t_two_files_open_at_once_are_two(ctest_t *test) {
    static pdl_file add;
    static pdl_file times;
    CHECK_EQ_U64(test, opened(&add, dl_kit_add(), dl_kit_add()), PDL_OK);
    CHECK_EQ_U64(test, opened(&times, dl_kit_times(), dl_kit_times()), PDL_OK);
    CHECK_EQ_I64(test, joined(&add), 9);
    CHECK_EQ_I64(test, joined(&times), 20);
    CHECK_EQ_U64(test, pdl_close(&add), PDL_OK);
    CHECK_EQ_I64(test, joined(&times), 20);
    CHECK_EQ_U64(test, pdl_close(&times), PDL_OK);
}

static void t_another_contract_is_refused_before_a_table_is_read(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    int32_t source = dl_kit_file(dl_kit_add());
    dl_kit_ask(&asked, source, dl_kit_add());
    for (uint32_t index = 0; index < PART_NUMBERS; index++) {
        dl_kit_ask(&asked, source, dl_kit_add());
        asked.numbers[index]++;
        CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_NUMBERS);
        CHECK(test, file.exported == NULL);
    }
    dl_kit_ask(&asked, source, dl_kit_add());
    asked.order.symbol = "part_join";
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_SYMBOL);
    dl_kit_shut(source);
}

static void t_a_table_that_is_too_small_is_not_read(ctest_t *test) {
    static const uint32_t numbers[MANY_NUMBERS] = {PART_CONTRACT, sizeof(part_table)};
    pdl_file file;
    dl_kit_order asked;
    int32_t source = dl_kit_file(dl_kit_add());
    dl_kit_ask(&asked, source, dl_kit_add());
    asked.order.numbers = numbers;
    asked.order.number_count = MANY_NUMBERS;
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_SYMBOL);
    dl_kit_shut(source);
}

static void t_only_a_table_of_the_opened_file_itself_is_taken(ctest_t *test) {
    static const char table[] = "program_invocation_name";
    void *libc = dl_kit_libc();
    void *program = dl_kit_program();
    CHECK(test, libc != NULL);
    CHECK(test, program != NULL);
    CHECK(test, pdl_sys_symbol(libc, table, sizeof(char *)) != NULL);
    CHECK(test, pdl_sys_symbol(libc, table, sizeof(char *) + 1) == NULL);
    CHECK(test, pdl_sys_symbol(libc, "getpid", 1) == NULL);
    CHECK(test, pdl_sys_symbol(program, table, 1) == NULL);
    CHECK(test, pdl_sys_unload(libc));
    CHECK(test, pdl_sys_unload(program));
}

static void t_a_file_that_is_no_program_is_refused(ctest_t *test) {
    pdl_file file;
    dl_kit_part text = {(const unsigned char *)"no program at all", 17};
    dl_kit_part empty = {(const unsigned char *)"", 0};
    CHECK_EQ_U64(test, opened(&file, text, text), PDL_SHAPE);
    CHECK_EQ_U64(test, opened(&file, empty, empty), PDL_SIZE);
}

static uint32_t opened_and_closed(pdl_file *file, uint32_t times) {
    uint32_t good = 0;
    for (uint32_t turn = 0; turn < times; turn++) {
        good += opened(file, dl_kit_add(), dl_kit_add()) == PDL_OK && pdl_close(file) == PDL_OK ? 1u : 0u;
    }
    return good;
}

static void t_a_thousand_times_leave_nothing_behind(ctest_t *test) {
    pdl_file file;
    CHECK_EQ_U64(test, opened_and_closed(&file, WARM_TIMES), WARM_TIMES);
    CHECK(test, dl_kit_mappings() > 0 && dl_kit_descriptors() > 0);
    uint32_t mappings = dl_kit_mappings();
    uint32_t descriptors = dl_kit_descriptors();
    CHECK_EQ_U64(test, opened_and_closed(&file, MANY_TIMES), MANY_TIMES);
    CHECK(test, dl_kit_mappings() <= mappings + 2);
    CHECK_EQ_U64(test, dl_kit_descriptors(), descriptors);
}

CTEST_SUITE("open", {"the_ordered_file_is_opened_and_called", t_the_ordered_file_is_opened_and_called},
            {"another_file_with_the_same_name_is_refused", t_another_file_with_the_same_name_is_refused},
            {"one_changed_byte_is_refused", t_one_changed_byte_is_refused},
            {"a_shortened_file_is_refused", t_a_shortened_file_is_refused},
            {"a_table_that_is_too_small_is_not_read", t_a_table_that_is_too_small_is_not_read},
            {"only_a_table_of_the_opened_file_itself_is_taken", t_only_a_table_of_the_opened_file_itself_is_taken},
            {"two_files_open_at_once_are_two", t_two_files_open_at_once_are_two},
            {"another_contract_is_refused_before_a_table_is_read",
             t_another_contract_is_refused_before_a_table_is_read},
            {"a_file_that_is_no_program_is_refused", t_a_file_that_is_no_program_is_refused},
            {"a_thousand_times_leave_nothing_behind", t_a_thousand_times_leave_nothing_behind})

#include <elf.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/src/steps.h"
#include "lib/io/posix_dl/tests/dl_kit.h"
#include "lib/io/posix_dl/tests/part.h"

enum { FIXED_NUMBER = 200, NO_FILE_BYTES = 4096, CHANGED_CAP = 65536 };

static _Alignas(16) unsigned char never_opened[NO_FILE_BYTES];

static pdl_result copied(pdl_file *file, dl_kit_order *asked, dl_kit_part part) {
    *file = (pdl_file){.copy = -1};
    dl_kit_ask(asked, dl_kit_file(part), part);
    return pdl_step_copy(file, &asked->order);
}

static int32_t joined(const pdl_file *file) {
    const part_table *table = file->exported;
    return table == NULL ? -1 : table->join(4, 5);
}

static void t_a_file_exchanged_after_the_copy_is_not_opened(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    CHECK(test, dl_kit_rewrite(asked.order.source, dl_kit_times()));
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_OK);
    CHECK_EQ_I64(test, joined(&file), 9);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    dl_kit_shut(asked.order.source);
}

static void t_a_file_shortened_after_the_copy_is_opened_whole(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    CHECK(test, dl_kit_resize(asked.order.source, 0));
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_OK);
    CHECK_EQ_I64(test, joined(&file), 9);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    dl_kit_shut(asked.order.source);
}

static void t_the_copy_that_is_opened_cannot_be_written(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    CHECK(test, !dl_kit_flip(file.copy, 0));
    CHECK(test, !dl_kit_resize(file.copy, dl_kit_add().size - 1));
    CHECK(test, !dl_kit_resize(file.copy, dl_kit_add().size + 1));
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_OK), PDL_OK);
    dl_kit_shut(asked.order.source);
}

static void t_a_copy_that_cannot_be_read_is_refused(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    dl_kit_shut(file.copy);
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_COPY);
    CHECK(test, file.handle == NULL);
    dl_kit_shut(asked.order.source);
}

static void t_the_step_that_loads_compares_the_digest_itself(ctest_t *test) {
    static pdl_file file;
    dl_kit_order asked;
    dl_kit_order other;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_times()), PDL_OK);
    dl_kit_ask(&other, asked.order.source, dl_kit_add());
    CHECK_EQ_U64(test, pdl_step_load(&file, &other.order), PDL_DIGEST);
    CHECK(test, file.handle == NULL && file.exported == NULL);
    CHECK_EQ_U64(test, dl_kit_copies_mapped(), 0);
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_DIGEST), PDL_DIGEST);
    dl_kit_shut(asked.order.source);
}

static void t_a_copy_that_could_still_change_is_not_loaded(ctest_t *test) {
    dl_kit_order asked;
    dl_kit_ask(&asked, 0, dl_kit_add());
    pdl_file file = {.copy = dl_kit_open_copy(dl_kit_add()), .size = dl_kit_add().size};
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_COPY);
    CHECK(test, file.handle == NULL);
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_COPY), PDL_COPY);
}

static void t_a_copy_longer_than_what_is_checked_is_not_loaded(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    dl_kit_part front = {dl_kit_add().bytes, dl_kit_add().size - 1};
    dl_kit_shut(asked.order.source);
    dl_kit_ask(&asked, 0, front);
    file.size = front.size;
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_COPY);
    CHECK(test, file.handle == NULL);
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_COPY), PDL_COPY);
}

static pdl_result loaded_as(pdl_file *file, dl_kit_part part, int32_t number) {
    dl_kit_order asked;
    if (copied(file, &asked, part) != PDL_OK) return PDL_COPY;
    file->copy = dl_kit_move(file->copy, number);
    pdl_result result = pdl_step_load(file, &asked.order);
    dl_kit_shut(asked.order.source);
    return result;
}

static void t_a_name_that_the_loader_still_knows_is_refused(ctest_t *test) {
    static pdl_file add;
    static pdl_file times;
    CHECK_EQ_U64(test, loaded_as(&add, dl_kit_add(), FIXED_NUMBER), PDL_OK);
    CHECK_EQ_U64(test, loaded_as(&times, dl_kit_times(), FIXED_NUMBER), PDL_LOAD);
    CHECK_EQ_I64(test, joined(&times), -1);
    CHECK_EQ_STR(test, times.reason, "the loader still knows a file of this name");
    add.copy = -1;
    CHECK_EQ_U64(test, pdl_close(&add), PDL_OK);
    CHECK_EQ_U64(test, loaded_as(&times, dl_kit_times(), FIXED_NUMBER), PDL_OK);
    CHECK_EQ_I64(test, joined(&times), 20);
    CHECK_EQ_U64(test, pdl_close(&times), PDL_OK);
}

static void t_what_the_loader_does_not_take_leaves_nothing_open(ctest_t *test) {
    static unsigned char changed[CHANGED_CAP];
    dl_kit_part strange = {changed, dl_kit_add().size};
    CHECK(test, strange.size <= sizeof changed);
    memcpy(changed, dl_kit_add().bytes, strange.size);
    changed[offsetof(Elf64_Ehdr, e_machine)] ^= 1u;
    uint32_t before = dl_kit_descriptors();
    dl_kit_order asked;
    pdl_file file;
    CHECK_EQ_U64(test, copied(&file, &asked, strange), PDL_OK);
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_LOAD);
    CHECK(test, file.reason[0] != '\0');
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_LOAD), PDL_LOAD);
    dl_kit_shut(asked.order.source);
    CHECK_EQ_U64(test, dl_kit_descriptors(), before);
}

static void t_a_program_without_the_loader_says_so_and_touches_nothing(ctest_t *test) {
    uint32_t before = dl_kit_descriptors();
    dl_kit_order asked;
    pdl_file file;
    dl_kit_ask(&asked, dl_kit_file(dl_kit_add()), dl_kit_add());
    CHECK_EQ_U64(test, pdl_steps(&file, &asked.order, false), PDL_STATIC);
    CHECK(test, file.copy < 0 && file.handle == NULL && file.exported == NULL);
    dl_kit_shut(asked.order.source);
    CHECK_EQ_U64(test, dl_kit_descriptors(), before);
}

static void t_a_close_that_fails_is_told_and_can_be_tried_again(ctest_t *test) {
    pdl_file file;
    dl_kit_order asked;
    CHECK_EQ_U64(test, copied(&file, &asked, dl_kit_add()), PDL_OK);
    CHECK_EQ_U64(test, pdl_step_load(&file, &asked.order), PDL_OK);
    void *handle = file.handle;
    file.handle = never_opened;
    CHECK_EQ_U64(test, pdl_step_end(&file, PDL_NUMBERS), PDL_CLOSE);
    CHECK(test, file.reason[0] != '\0');
    CHECK(test, file.handle != NULL && file.copy >= 0 && file.exported == NULL);
    file.handle = handle;
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_ARG);
    dl_kit_shut(asked.order.source);
}

static void t_wrong_arguments_are_refused(ctest_t *test) {
    dl_kit_order asked;
    pdl_file file;
    dl_kit_ask(&asked, 0, dl_kit_add());
    CHECK_EQ_U64(test, pdl_open(NULL, &asked.order), PDL_ARG);
    CHECK_EQ_U64(test, pdl_open(&file, NULL), PDL_ARG);
    asked.order.number_count = 0;
    CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_ARG);
    CHECK_EQ_STR(test, pdl_result_name(PDL_NUMBERS), "numbers");
    CHECK_EQ_STR(test, pdl_result_name((pdl_result)99), "unknown");
}

static bool passes(const char *reason, pdl_result result) {
    pdl_file file = {.copy = -1};
    (void)snprintf(file.reason, sizeof file.reason, "%s", reason);
    return pdl_may_pass(&file, result);
}

static void t_only_what_comes_from_the_moment_may_pass(ctest_t *test) {
    static const pdl_result final[] = {PDL_OK, PDL_ARG, PDL_STATIC, PDL_SIZE, PDL_DIGEST, PDL_SHAPE, PDL_LOAD, PDL_SYMBOL, PDL_NUMBERS, PDL_CLOSE};
    static const char no_memory[] = "/proc/self/fd/5: failed to map segment from shared object: Cannot allocate memory";
    for (size_t index = 0; index < sizeof final / sizeof final[0]; index++) CHECK(test, !passes("", final[index]));
    CHECK(test, passes("", PDL_COPY) && passes(no_memory, PDL_LOAD));
    CHECK(test, !passes(no_memory, PDL_SYMBOL) && !pdl_may_pass(NULL, PDL_LOAD));
    CHECK(test, !passes("/proc/self/fd/5: undefined symbol: Cannot allocate memory in this", PDL_LOAD));
}

CTEST_SUITE("steps",
            {"a_file_exchanged_after_the_copy_is_not_opened", t_a_file_exchanged_after_the_copy_is_not_opened},
            {"a_file_shortened_after_the_copy_is_opened_whole", t_a_file_shortened_after_the_copy_is_opened_whole},
            {"the_step_that_loads_compares_the_digest_itself", t_the_step_that_loads_compares_the_digest_itself},
            {"a_copy_that_could_still_change_is_not_loaded", t_a_copy_that_could_still_change_is_not_loaded},
            {"a_copy_longer_than_what_is_checked_is_not_loaded", t_a_copy_longer_than_what_is_checked_is_not_loaded},
            {"the_copy_that_is_opened_cannot_be_written", t_the_copy_that_is_opened_cannot_be_written},
            {"a_copy_that_cannot_be_read_is_refused", t_a_copy_that_cannot_be_read_is_refused},
            {"a_name_that_the_loader_still_knows_is_refused", t_a_name_that_the_loader_still_knows_is_refused},
            {"what_the_loader_does_not_take_leaves_nothing_open", t_what_the_loader_does_not_take_leaves_nothing_open},
            {"a_program_without_the_loader_says_so_and_touches_nothing", t_a_program_without_the_loader_says_so_and_touches_nothing},
            {"a_close_that_fails_is_told_and_can_be_tried_again", t_a_close_that_fails_is_told_and_can_be_tried_again},
            {"only_what_comes_from_the_moment_may_pass", t_only_what_comes_from_the_moment_may_pass},
            {"wrong_arguments_are_refused", t_wrong_arguments_are_refused})

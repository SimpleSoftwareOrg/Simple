#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/src/sys.h"
#include "lib/io/posix_dl/tests/dl_kit.h"
#include "lib/io/posix_dl/tests/part.h"

enum { MANY_TIMES = 1000, WARM_TIMES = 50, MANY_NUMBERS = 16, PLACES = 8 };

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

static bool lies_in(pdl_span span, uintptr_t address) {
    return address >= span.start && address < span.end;
}

static void t_the_range_of_a_file_holds_its_table_and_its_code(ctest_t *test) {
    pdl_file file;
    pdl_span span = {.start = 0};
    const part_table *table;
    CHECK_EQ_U64(test, opened(&file, dl_kit_add(), dl_kit_add()), PDL_OK);
    CHECK(test, pdl_range(&file, &span));
    table = file.exported;
    CHECK(test, lies_in(span, (uintptr_t)table) && lies_in(span, (uintptr_t)table->join));
    CHECK(test, !lies_in(span, (uintptr_t)&file) && !lies_in(span, (uintptr_t)pdl_range));
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    CHECK(test, !pdl_range(&file, &span) && !pdl_range(NULL, &span));
}

static bool lies_in_a_part(const pdl_parts *parts, uintptr_t address) {
    for (uint32_t index = 0; index < parts->count; index++) {
        if (lies_in(parts->spans[index], address)) return true;
    }
    return false;
}

static void t_the_parts_of_a_file_leave_out_what_the_loader_reads(ctest_t *test) {
    static pdl_file file;
    pdl_parts parts;
    pdl_span span;
    const part_table *table;
    CHECK_EQ_U64(test, opened(&file, dl_kit_add(), dl_kit_add()), PDL_OK);
    CHECK(test, pdl_parts_of(&file, &parts) && pdl_range(&file, &span));
    table = file.exported;
    CHECK(test, lies_in_a_part(&parts, (uintptr_t)table) && lies_in_a_part(&parts, (uintptr_t)table->join));
    CHECK(test, !lies_in_a_part(&parts, span.start) && !lies_in_a_part(&parts, span.end));
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    CHECK(test, !pdl_parts_of(&file, &parts) && !pdl_parts_of(NULL, &parts));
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

static bool lies_apart(pdl_span left, pdl_span right) {
    return left.end <= right.start || right.end <= left.start;
}

static bool placed(dl_kit_part part, pdl_span *place) {
    static pdl_file file;
    return opened(&file, part, part) == PDL_OK && pdl_range(&file, place) && pdl_close(&file) == PDL_OK;
}

static void t_the_place_of_a_closed_file_is_never_given_out_again(ctest_t *test) {
    static pdl_span places[PLACES];
    for (size_t index = 0; index < PLACES; index++) {
        CHECK(test, placed(index % 2u == 0 ? dl_kit_add() : dl_kit_times(), &places[index]));
        for (size_t before = 0; before < index; before++) CHECK(test, lies_apart(places[before], places[index]));
    }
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
        CHECK(test, file.exported == NULL && file.found == asked.numbers[0] - (index == 0 ? 1u : 0u));
        asked.numbers[index] -= 2u;
        CHECK_EQ_U64(test, pdl_open(&file, &asked.order), PDL_NUMBERS);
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
    dl_kit_known known;
    CHECK(test, dl_kit_know(&known));
    CHECK(test, pdl_sys_is_table(known.libc, known.table, sizeof(char *)));
    CHECK(test, !pdl_sys_is_table(known.libc, known.table, sizeof(char *) + 1));
    CHECK(test, !pdl_sys_is_table(known.libc, known.function, 1));
    CHECK(test, !pdl_sys_is_table(known.program, known.table, 1));
    CHECK(test, dl_kit_forget(&known));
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
    uint32_t descriptors = dl_kit_descriptors();
    CHECK(test, descriptors > 0);
    CHECK_EQ_U64(test, opened_and_closed(&file, MANY_TIMES), MANY_TIMES);
    CHECK_EQ_U64(test, dl_kit_descriptors(), descriptors);
    CHECK_EQ_U64(test, dl_kit_copies_mapped(), 0);
    CHECK_EQ_U64(test, opened(&file, dl_kit_add(), dl_kit_add()), PDL_OK);
    CHECK(test, dl_kit_copies_mapped() > 0);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    CHECK_EQ_U64(test, dl_kit_copies_mapped(), 0);
}

static void t_a_file_is_opened_in_turns_without_its_source(ctest_t *test) {
    static pdl_file file;
    dl_kit_order asked;
    dl_kit_order later;
    dl_kit_ask(&asked, dl_kit_file(dl_kit_add()), dl_kit_add());
    CHECK_EQ_U64(test, pdl_begin(&file, &asked.order), PDL_GOING);
    CHECK(test, dl_kit_rewrite(asked.order.source, dl_kit_times()));
    dl_kit_shut(asked.order.source);
    dl_kit_ask(&later, -1, dl_kit_add());
    CHECK_EQ_U64(test, pdl_turn(&file, &later.order), PDL_GOING);
    CHECK(test, file.handle == NULL && file.exported == NULL);
    CHECK_EQ_U64(test, pdl_turn(&file, &later.order), PDL_OK);
    CHECK_EQ_I64(test, joined(&file), 9);
    CHECK_EQ_U64(test, pdl_turn(&file, &later.order), PDL_ARG);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
}

static void t_a_turn_refuses_another_digest_and_leaves_nothing_open(ctest_t *test) {
    static pdl_file file;
    dl_kit_order asked;
    dl_kit_order other;
    dl_kit_ask(&asked, dl_kit_file(dl_kit_add()), dl_kit_add());
    dl_kit_ask(&other, -1, dl_kit_times());
    CHECK_EQ_U64(test, pdl_begin(&file, &other.order), PDL_ARG);
    CHECK_EQ_U64(test, pdl_begin(&file, &asked.order), PDL_GOING);
    dl_kit_shut(asked.order.source);
    CHECK_EQ_U64(test, pdl_turn(&file, &other.order), PDL_GOING);
    CHECK_EQ_U64(test, pdl_turn(&file, &other.order), PDL_DIGEST);
    CHECK(test, file.handle == NULL && file.exported == NULL && file.copy == -1);
    CHECK_EQ_U64(test, dl_kit_copies_mapped(), 0);
    CHECK_EQ_U64(test, pdl_turn(&file, &other.order), PDL_COPY);
    CHECK_EQ_U64(test, pdl_turn(NULL, &other.order), PDL_ARG);
}

CTEST_SUITE("open", {"a_file_is_opened_in_turns_without_its_source", t_a_file_is_opened_in_turns_without_its_source},
            {"a_turn_refuses_another_digest_and_leaves_nothing_open", t_a_turn_refuses_another_digest_and_leaves_nothing_open},
            {"the_ordered_file_is_opened_and_called", t_the_ordered_file_is_opened_and_called},
            {"the_range_of_a_file_holds_its_table_and_its_code", t_the_range_of_a_file_holds_its_table_and_its_code},
            {"the_parts_of_a_file_leave_out_what_the_loader_reads", t_the_parts_of_a_file_leave_out_what_the_loader_reads},
            {"another_file_with_the_same_name_is_refused", t_another_file_with_the_same_name_is_refused},
            {"one_changed_byte_is_refused", t_one_changed_byte_is_refused},
            {"a_shortened_file_is_refused", t_a_shortened_file_is_refused},
            {"a_table_that_is_too_small_is_not_read", t_a_table_that_is_too_small_is_not_read},
            {"only_a_table_of_the_opened_file_itself_is_taken", t_only_a_table_of_the_opened_file_itself_is_taken},
            {"two_files_open_at_once_are_two", t_two_files_open_at_once_are_two},
            {"the_place_of_a_closed_file_is_never_given_out_again", t_the_place_of_a_closed_file_is_never_given_out_again},
            {"another_contract_is_refused_before_a_table_is_read",
             t_another_contract_is_refused_before_a_table_is_read},
            {"a_file_that_is_no_program_is_refused", t_a_file_that_is_no_program_is_refused},
            {"a_thousand_times_leave_nothing_behind", t_a_thousand_times_leave_nothing_behind})

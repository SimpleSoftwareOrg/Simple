#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landorder/tests/landorder_kit.h"

enum { LONG_ORDER = 261451, LONG_BYTES = 262146, LITTLE = 100 };

static landorder_kit_text text;
static landorder_kit_text again;
static landorder order;
static landorder seen;
static char letters[LONG_BYTES];

static const landorder *sample(landorder_form form) {
    return &landorder_kit_samples[form - LANDORDER_FORM_FIT];
}

static void take_sample(landorder_form form) {
    memcpy(&order, sample(form), sizeof order);
}

static void read_sample(ctest_t *test, landorder_form form) {
    CHECK_EQ_U64(test, landorder_read(&seen, form, core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT])).fault, LANDORDER_FINE);
    CHECK_EQ_U64(test, seen.form, form);
}

static bool same(core_str_t found, const char *wanted) {
    return core_str_eq(found, core_str_from_cstr(wanted));
}

static void t_the_text_of_each_form_is_fixed(ctest_t *test) {
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        const char *fixed = landorder_kit_texts[form - LANDORDER_FORM_FIT];
        core_str_t written = landorder_kit_write(&text, sample(form));
        CHECK_EQ_MEM(test, written.ptr, written.len, fixed, strlen(fixed));
        read_sample(test, form);
        written = landorder_kit_write(&again, &seen);
        CHECK_EQ_MEM(test, written.ptr, written.len, fixed, strlen(fixed));
    }
}

static void t_a_move_is_read_into_its_places(ctest_t *test) {
    const landorder_move *move = &seen.content.move;
    read_sample(test, LANDORDER_FORM_MOVE);
    CHECK_EQ_U64(test, move->agreements, 2);
    CHECK_EQ_U64(test, move->agreement[1].folders, 2);
    CHECK(test, same(move->agreement[1].folder[1].folder, "lib/b"));
    CHECK_EQ_U64(test, move->red[0].proof, 981);
    CHECK_EQ_U64(test, move->agreement[0].who, 0);
    CHECK_EQ_U64(test, move->agreement[0].class, LANDORDER_CLASS_REPAIR_LATEST);
    CHECK_EQ_U64(test, move->agreement[0].run, 8589934592);
    CHECK_EQ_U64(test, move->agreement[0].run_cluster, 4);
    CHECK_EQ_U64(test, move->agreement[0].run_epoch, 9);
}

static void t_a_fitted_is_read_into_its_places(ctest_t *test) {
    const landorder_fitted *fitted = &seen.content.fitted;
    read_sample(test, LANDORDER_FORM_FITTED);
    CHECK(test, same(fitted->path[1].path, "lib/a/a file.c"));
    CHECK_EQ_U64(test, fitted->with.change, 57);
    CHECK_EQ_U64(test, fitted->with.version, 2);
    CHECK_EQ_U64(test, fitted->steps, 2);
    CHECK_EQ_U64(test, fitted->step[1].built_on, LANDORDER_BUILT_ON_SAME_FOLDERS);
    CHECK_EQ_U64(test, fitted->step[1].built_on_landing, 410);
    CHECK_EQ_U64(test, fitted->step[1].layout, LANDORDER_LAYOUT_YES);
    CHECK_EQ_U64(test, fitted->step[1].protected, LANDORDER_PROTECTED_OWNER);
    CHECK(test, same(fitted->step[1].folder[1].folder, "lib/b"));
}

static void t_the_small_results_are_read_into_their_places(ctest_t *test) {
    const landorder_not_agreed *answer = &seen.content.not_agreed;
    read_sample(test, LANDORDER_FORM_MOVED);
    CHECK_EQ_U64(test, seen.content.moved.landing, 412);
    read_sample(test, LANDORDER_FORM_NOT_AGREED);
    CHECK_EQ_U64(test, answer->why, LANDORDER_NOT_AGREED_OWNER);
    CHECK_EQ_U64(test, answer->settled, 4294967296);
    CHECK_EQ_U64(test, answer->cluster, 1);
    CHECK_EQ_U64(test, answer->epoch, 3);
    CHECK_EQ_U64(test, answer->run, 0);
}

static void edge_comes_back(ctest_t *test, landorder_form form, bool large, uint64_t bytes) {
    core_str_t written;
    core_str_t back;
    landorder_kit_edge(&order, form, large);
    written = landorder_kit_write(&text, &order);
    CHECK_EQ_U64(test, written.len, bytes);
    CHECK_EQ_U64(test, landorder_read(&seen, form, written).fault, LANDORDER_FINE);
    back = landorder_kit_write(&again, &seen);
    CHECK(test, core_str_eq(back, written));
}

static void t_the_smallest_and_the_largest_come_back(ctest_t *test) {
    static const uint64_t smallest[LANDORDER_KIT_FORMS] = {202, 197, 196, 144, 154, 169, 159, 163};
    static const uint64_t largest[LANDORDER_KIT_FORMS] = {246949, 223859, 8740, 3468, 236110, 581, 562, 265};
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        edge_comes_back(test, form, false, smallest[form - LANDORDER_FORM_FIT]);
        edge_comes_back(test, form, true, largest[form - LANDORDER_FORM_FIT]);
    }
}

static void t_a_message_with_a_line_that_looks_like_ours(ctest_t *test) {
    const landorder_fit *fit = &seen.content.fit;
    read_sample(test, LANDORDER_FORM_FIT);
    CHECK_EQ_U64(test, fit->changes, 2);
    CHECK_EQ_U64(test, fit->change[0].message.len, 47);
    CHECK(test, same(fit->change[0].message, "Count the reds\n\nend\nlandorder fit 1\nchange 9.9\n"));
    CHECK_EQ_U64(test, fit->change[1].change.change, 60);
}

static void t_a_result_that_was_cut_off_is_no_result(ctest_t *test) {
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        core_str_t whole = core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT]);
        for (size_t length = 0; length < whole.len; length++) {
            CHECK_EQ_U64(test, landorder_read(&seen, form, (core_str_t){whole.ptr, length}).fault, LANDORDER_CUT_OFF);
            CHECK_EQ_U64(test, seen.form, 0);
        }
    }
}

static void t_a_text_above_the_limit(ctest_t *test) {
    core_str_t written;
    landorder_refusal refusal;
    memset(letters, 'x', sizeof letters);
    take_sample(LANDORDER_FORM_MOVE);
    order.content.move.order = (core_str_t){letters, LONG_ORDER};
    written = landorder_kit_write(&text, &order);
    CHECK_EQ_U64(test, written.len, LANDORDER_BYTES);
    CHECK_EQ_U64(test, landorder_read(&seen, LANDORDER_FORM_MOVE, written).fault, LANDORDER_FINE);
    CHECK_EQ_U64(test, seen.content.move.order.len, LONG_ORDER);
    core_buf_put_char(&text.into, '\n');
    refusal = landorder_read(&seen, LANDORDER_FORM_MOVE, core_buf_str(&text.into));
    CHECK_EQ_U64(test, refusal.fault, LANDORDER_TOO_LONG);
    CHECK_EQ_U64(test, refusal.line, 0);
    CHECK_EQ_U64(test, seen.form, 0);
    order.content.move.order.len++;
    CHECK(test, core_buf_init(&again.into, again.bytes, sizeof again.bytes));
    CHECK_EQ_U64(test, landorder_write(&again.into, &order), LANDORDER_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&again.into), 0);
}

static void t_a_record_keeps_nothing_of_the_one_before(ctest_t *test) {
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        core_str_t fixed = core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT]);
        memset(&seen, 1, sizeof seen);
        memset(&order, 0, sizeof order);
        CHECK_EQ_U64(test, landorder_read(&seen, form, fixed).fault, LANDORDER_FINE);
        CHECK_EQ_U64(test, landorder_read(&order, form, fixed).fault, LANDORDER_FINE);
        CHECK(test, memcmp(&seen, &order, sizeof seen) == 0);
    }
}

static void t_the_store_takes_the_longest_text(ctest_t *test) {
    memset(letters, 'x', sizeof letters);
    take_sample(LANDORDER_FORM_MOVE);
    order.content.move.order = (core_str_t){letters, LONG_ORDER};
    CHECK(test, core_buf_init(&again.into, again.bytes, LANDORDER_STORE_BYTES));
    CHECK_EQ_U64(test, landorder_write(&again.into, &order), LANDORDER_FINE);
    CHECK(test, core_buf_init(&again.into, again.bytes, LANDORDER_STORE_BYTES - 1));
    CHECK_EQ_U64(test, landorder_write(&again.into, &order), LANDORDER_TOO_LONG);
}

static void t_writing_goes_behind_what_is_there(ctest_t *test) {
    const landorder *moved = sample(LANDORDER_FORM_MOVED);
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    core_buf_put_str(&text.into, core_str_from_cstr("before"));
    take_sample(LANDORDER_FORM_MOVED);
    order.content.moved.result = 0;
    CHECK_EQ_U64(test, landorder_write(&text.into, &order), LANDORDER_BAD_VALUE);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into), "before");
    CHECK_EQ_U64(test, landorder_write(&text.into, moved), LANDORDER_FINE);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into) + strlen("before"), landorder_kit_texts[LANDORDER_FORM_MOVED - 1]);
    CHECK(test, core_buf_init(&text.into, text.bytes, LITTLE));
    CHECK_EQ_U64(test, landorder_write(&text.into, moved), LANDORDER_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&text.into), 0);
}

static void t_each_fault_has_its_name(ctest_t *test) {
    static const char *const names[] = {"fine", "unknown form", "cut off", "line unknown", "line missing", "line twice",
                                        "bad value", "too long", "too many", "text after end", "unknown fault"};
    for (uint32_t fault = 0; fault <= 10u; fault++) {
        CHECK_EQ_STR(test, landorder_fault_text((landorder_fault)fault), names[fault]);
    }
}

static void write_refused(ctest_t *test, landorder_fault fault) {
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    CHECK_EQ_U64(test, landorder_write(&text.into, &order), fault);
    CHECK_EQ_U64(test, core_buf_len(&text.into), 0);
}

static void number_refused(ctest_t *test, uint32_t *place, uint32_t wrong, landorder_fault fault) {
    uint32_t right = *place;
    *place = wrong;
    write_refused(test, fault);
    *place = right;
}

static void text_refused(ctest_t *test, core_str_t *place, core_str_t wrong, landorder_fault fault) {
    core_str_t right = *place;
    *place = wrong;
    write_refused(test, fault);
    *place = right;
}

static void t_writing_refuses_the_same_texts(ctest_t *test) {
    core_str_t none = {"", 0};
    memset(letters, 'x', sizeof letters);
    take_sample(LANDORDER_FORM_MOVED);
    text_refused(test, &order.content.moved.commit, none, LANDORDER_BAD_VALUE);
    text_refused(test, &order.content.moved.why, core_str_from_cstr("one\ntwo"), LANDORDER_BAD_VALUE);
    text_refused(test, &order.content.moved.why, (core_str_t){letters, 401}, LANDORDER_TOO_LONG);
    take_sample(LANDORDER_FORM_COPY);
    text_refused(test, &order.content.copy.place, none, LANDORDER_BAD_VALUE);
    take_sample(LANDORDER_FORM_MOVE);
    text_refused(test, &order.content.move.question, (core_str_t){letters, 1025}, LANDORDER_TOO_LONG);
}

static void t_writing_refuses_the_same_numbers(ctest_t *test) {
    landorder_step *step = &order.content.fitted.step[1];
    take_sample(LANDORDER_FORM_MOVED);
    number_refused(test, &order.content.moved.result, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &order.content.moved.result, 8, LANDORDER_BAD_VALUE);
    take_sample(LANDORDER_FORM_FIT);
    number_refused(test, &order.content.fit.changes, 17, LANDORDER_TOO_MANY);
    take_sample(LANDORDER_FORM_NOT_AGREED);
    number_refused(test, &order.content.not_agreed.why, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &order.content.not_agreed.why, 4, LANDORDER_BAD_VALUE);
    take_sample(LANDORDER_FORM_AGREEMENT);
    number_refused(test, &order.content.agreement.class, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &order.content.agreement.class, 4, LANDORDER_BAD_VALUE);
    take_sample(LANDORDER_FORM_FITTED);
    number_refused(test, &step->built_on, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &step->built_on, 5, LANDORDER_BAD_VALUE);
    number_refused(test, &step->layout, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &step->layout, 4, LANDORDER_BAD_VALUE);
    number_refused(test, &step->protected, 0, LANDORDER_BAD_VALUE);
    number_refused(test, &step->protected, 6, LANDORDER_BAD_VALUE);
    number_refused(test, &step->folders, 33, LANDORDER_TOO_MANY);
}

static void t_writing_refuses_an_unknown_form(ctest_t *test) {
    take_sample(LANDORDER_FORM_MOVED);
    order.form = (landorder_form)0;
    write_refused(test, LANDORDER_UNKNOWN_FORM);
    order.form = (landorder_form)9;
    write_refused(test, LANDORDER_UNKNOWN_FORM);
    CHECK_EQ_U64(test, landorder_read(&seen, (landorder_form)9, core_str_from_cstr(landorder_kit_texts[0])).fault, LANDORDER_UNKNOWN_FORM);
}

CTEST_SUITE("landorder_form", {"the_text_of_each_form_is_fixed", t_the_text_of_each_form_is_fixed},
            {"a_move_is_read_into_its_places", t_a_move_is_read_into_its_places},
            {"a_fitted_is_read_into_its_places", t_a_fitted_is_read_into_its_places},
            {"the_small_results_are_read_into_their_places", t_the_small_results_are_read_into_their_places},
            {"the_smallest_and_the_largest_come_back", t_the_smallest_and_the_largest_come_back},
            {"a_message_with_a_line_that_looks_like_ours", t_a_message_with_a_line_that_looks_like_ours},
            {"a_result_that_was_cut_off_is_no_result", t_a_result_that_was_cut_off_is_no_result},
            {"a_text_above_the_limit", t_a_text_above_the_limit},
            {"a_record_keeps_nothing_of_the_one_before", t_a_record_keeps_nothing_of_the_one_before},
            {"the_store_takes_the_longest_text", t_the_store_takes_the_longest_text},
            {"writing_goes_behind_what_is_there", t_writing_goes_behind_what_is_there},
            {"each_fault_has_its_name", t_each_fault_has_its_name},
            {"writing_refuses_the_same_texts", t_writing_refuses_the_same_texts},
            {"writing_refuses_the_same_numbers", t_writing_refuses_the_same_numbers},
            {"writing_refuses_an_unknown_form", t_writing_refuses_an_unknown_form})

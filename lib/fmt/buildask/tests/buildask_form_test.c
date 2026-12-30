#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

enum { LONG_BYTES = BUILDASK_GAPS_BYTES + 2, SMALL_BYTES = 512, OWN_KEY = 1, OWN_REQUIRED = 10, OWN_VERSION = 11 };

static buildaskkit_text text;
static buildaskkit_text again;
static buildask_question question;
static buildask_order order;
static buildask_answer answer;
static buildask_question seen_question;
static buildask_order seen_order;
static buildask_answer seen_answer;
static char changed[BUILDASKKIT_BYTES];
static char small[SMALL_BYTES];

#define ZEROS "00000000000000000000000000000000000000000000000000000000000000"

static const char question_text[] = "build question 2\nproject simple\ntree 01" ZEROS "\nagainst 02" ZEROS
                                    "\nkind whole\nuse land\nmodes release+san+fuzz\ntargets //lib/a:a_test //lib/b:b_test\npart 1 of 2\n"
                                    "required 0a" ZEROS "\nengine 05" ZEROS "\nimage 03" ZEROS "\npolicy 04" ZEROS
                                    "\nwall 600000\nmemory 8000000000\nstore none\nasker 06" ZEROS "\n";

static const char answer_text[] = "build answer 2\nkey 01" ZEROS "\nasker 06" ZEROS
                                  "\nverdict red\nlevel clean-machine\nclass quick\nengine 05" ZEROS
                                  "\nmachine 0\nrequired 9\ncovered 8\nran 7\nstored 4\nnot covered new inputs\nwaited 40\nfirst red 5000\nended 61000\n"
                                  "peak 3000000000\nlog 08" ZEROS "\nreds 1\ntouched 2\nchecks 3\nred 7 //lib/a:a_test\nsays want 3, got 4\n"
                                  "file lib/a/a.h\nfile lib/a/src/a.c\ncheck did-not-run drawn 77 0 0b" ZEROS " names\n"
                                  "check nothing trial 0 15 0b" ZEROS " pictures\ncheck green always 0 412 09" ZEROS " structure\n";

static core_str_t with(const char *whole, const char *old, const char *fresh) {
    core_str_t head;
    core_str_t tail;
    core_buf_t into;
    if (!core_str_split_once(core_str_from_cstr(whole), core_str_from_cstr(old), &head, &tail) || !core_buf_init(&into, changed, sizeof changed)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&into, head);
    core_buf_put_str(&into, core_str_from_cstr(fresh));
    core_buf_put_str(&into, tail);
    return core_buf_str(&into);
}

static bool question_refused(core_str_t written) {
    static const buildask_question zeros;
    memset(&seen_question, 1, sizeof seen_question);
    return written.len > 0u && !buildask_question_read(written, &seen_question) && memcmp(&seen_question, &zeros, sizeof zeros) == 0;
}

static bool answer_refused(core_str_t written) {
    static const buildask_answer zeros;
    memset(&seen_answer, 1, sizeof seen_answer);
    return written.len > 0u && !buildask_answer_read(written, &seen_answer) && memcmp(&seen_answer, &zeros, sizeof zeros) == 0;
}

static bool order_refused(core_str_t written) {
    static const buildask_order zeros;
    memset(&seen_order, 1, sizeof seen_order);
    return !buildask_order_read(written, &seen_order) && memcmp(&seen_order, &zeros, sizeof zeros) == 0;
}

static void t_all_three_records_read_back_equal(ctest_t *test) {
    core_str_t written;
    core_str_t back;
    buildaskkit_order(&order);
    order.ended_count = BUILDASK_ENDED;
    written = buildaskkit_write_order(&text, &order);
    CHECK(test, written.len > 0u && buildask_order_read(written, &seen_order));
    back = buildaskkit_write_order(&again, &seen_order);
    CHECK_EQ_MEM(test, back.ptr, back.len, written.ptr, written.len);
    CHECK(test, memcmp(&order.digest, &seen_order.digest, sizeof order.digest) == 0);
    CHECK_EQ_U64(test, seen_order.ended[1].edit, 3);
    buildaskkit_full(&answer, &order.question);
    written = buildaskkit_write_answer(&text, &answer);
    CHECK(test, written.len > 0u && buildask_answer_read(written, &seen_answer));
    back = buildaskkit_write_answer(&again, &seen_answer);
    CHECK_EQ_MEM(test, back.ptr, back.len, written.ptr, written.len);
    CHECK_EQ_U64(test, seen_answer.red, BUILDASK_REDS + 1);
    CHECK_EQ_U64(test, seen_answer.checks[BUILDASK_CHECKS - 1].milliseconds, BUILDASK_CHECKS - 1);
    CHECK(test, core_str_eq(seen_answer.reds[BUILDASK_REDS - 1].text, core_str_from_cstr("want 3, got 4")));
}

static void question_with_own_values(void) {
    buildaskkit_question(&question);
    question.targets = core_str_from_cstr("//lib/a:a_test //lib/b:b_test");
    question.parts = 2;
    question.modes = BUILDASK_RELEASE | BUILDASK_SANITIZER | BUILDASK_FUZZ;
    question.required = buildaskkit_digest(OWN_REQUIRED);
    question.store = BUILDASK_STORE_NONE;
}

static void rows_with_own_values(void) {
    answer.red = 1;
    answer.reds[0] = (buildask_red){core_str_from_cstr("//lib/a:a_test"), core_str_from_cstr("want 3, got 4"), 7};
    answer.touched = 2;
    answer.touched_names[1] = answer.touched_names[0];
    answer.touched_names[0] = core_str_from_cstr("lib/a/a.h");
    answer.check_count = 3;
    answer.checks[2] = answer.checks[0];
    answer.checks[0] = (buildask_check_row){core_str_from_cstr("names"), buildaskkit_digest(OWN_VERSION), 0, 77, BUILDASK_CHECK_DID_NOT_RUN,
                                             BUILDASK_DRAWN};
    answer.checks[1] = (buildask_check_row){core_str_from_cstr("pictures"), buildaskkit_digest(OWN_VERSION), 15, 0, BUILDASK_CHECK_NOTHING,
                                             BUILDASK_TRIAL};
}

static void answer_with_own_values(void) {
    question.key = buildaskkit_digest(OWN_KEY);
    buildaskkit_answer(&answer, &question);
    answer.verdict = BUILDASK_RED;
    answer.level = BUILDASK_CLEAN_MACHINE;
    answer.engine_class = BUILDASK_QUICK;
    answer.machine = 0;
    answer.required = 9;
    answer.covered = 8;
    answer.ran = 7;
    answer.stored = 4;
    answer.first_red_ms = 5000;
    answer.not_covered = core_str_from_cstr("new inputs");
    rows_with_own_values();
}

static void t_the_text_of_each_record_is_fixed(ctest_t *test) {
    question_with_own_values();
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into), question_text);
    CHECK(test, buildask_question_read(core_str_from_cstr(question_text), &seen_question));
    answer_with_own_values();
    CHECK(test, buildaskkit_write_answer(&text, &answer).len > 0u);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into), answer_text);
    CHECK(test, buildask_answer_read(core_str_from_cstr(answer_text), &seen_answer));
    buildaskkit_order(&order);
    CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
    CHECK(test, core_str_starts_with(core_buf_str(&text.into),
                                     core_str_from_cstr("build order 2\nworkspace 17\nedit 204\ntable 07" ZEROS
                                                        "\navoid 136\nended 2\ngone 12 edit 90\ngone 15 edit 3\nbuild question 2\nproject simple\n")));
}

static void other_versions_are_refused(ctest_t *test, const char *question_version, const char *order_version, const char *answer_version) {
    CHECK(test, question_refused(with(question_text, "question 2", question_version)));
    CHECK(test, answer_refused(with(answer_text, "answer 2", answer_version)));
    buildaskkit_order(&order);
    CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
    CHECK(test, order_refused(with(core_buf_cstr(&text.into), "order 2", order_version)));
    CHECK(test, order_refused(with(core_buf_cstr(&text.into), "question 2", question_version)));
}

static void t_version_1_is_refused(ctest_t *test) {
    other_versions_are_refused(test, "question 1", "order 1", "answer 1");
    CHECK(test, question_refused(with(question_text, "store none\n", "")));
    CHECK(test, answer_refused(with(answer_text, "machine 0\n", "")));
    CHECK(test, order_refused(with(core_buf_cstr(&text.into), "avoid 136\n", "")));
}

static void t_a_later_version_is_refused(ctest_t *test) {
    other_versions_are_refused(test, "question 3", "order 3", "answer 3");
}

static void t_a_cut_text_and_a_longer_one_are_refused(ctest_t *test) {
    core_str_t written;
    uint32_t taken = 0;
    buildaskkit_order(&order);
    written = buildaskkit_write_order(&text, &order);
    for (size_t len = 0; len < written.len; len++) {
        taken += order_refused((core_str_t){written.ptr, len}) ? 0u : 1u;
    }
    for (size_t len = 1; len < sizeof answer_text - 1u; len++) {
        taken += answer_refused((core_str_t){answer_text, len}) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, taken, 0);
    CHECK(test, order_refused(with(core_buf_cstr(&text.into), "asker 06" ZEROS "\n", "asker 06" ZEROS "\n\n")));
    CHECK(test, answer_refused(with(answer_text, "structure\n", "structure\n\n")));
    CHECK(test, answer_refused(with(answer_text, "checks 3", "checks 4")));
    CHECK(test, answer_refused(with(answer_text, "touched 2", "touched 1")));
}

static void t_there_is_one_way_to_write_a_question(ctest_t *test) {
    static const char *const changes[][2] = {
        {"wall 600000", "wall 0600000"},
        {"wall 600000", "wall "},
        {"wall 600000", "wall -1"},
        {"memory 8", "memory  8"},
        {"part 1", "part 18446744073709551616"},
        {"release+san", "san+release"},
        {"kind whole", "kind "},
        {"use land", "use lands"},
        {"store none", "store "},
        {"store none", "store some"},
        {"policy 04", "policy 0A"},
        {"policy 04", "policy 4"},
        {"policy 04", "policy 004"},
        {"project simple", "project "},
        {"project simple", "project sim\tple"},
        {"project simple", "project sim\x7fple"},
        {"//lib/a:a_test //lib/b:b_test", "//lib/b:b_test //lib/a:a_test"},
        {"//lib/a:a_test //lib/b:b_test", "//lib/a:a_test //lib/a:a_test"},
        {"//lib/a:a_test //lib/b:b_test", "//lib/a:a_test "},
        {"//lib/a:a_test //lib/b:b_test", "//lib/a:a_test  //lib/b:b_test"},
    };
    CHECK(test, buildask_question_read(core_str_from_cstr(question_text), &seen_question));
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_STR(test, question_refused(with(question_text, changes[index][0], changes[index][1])) ? "refused" : changes[index][1], "refused");
    }
}

static void t_a_question_that_makes_no_sense_is_refused(ctest_t *test) {
    static const char *const changes[][2] = {
        {"tree 01", "tree 00"},     {"engine 05", "engine 00"},     {"image 03", "image 00"},       {"required 0a", "required 00"},
        {"part 1 of", "part 0 of"}, {"part 1 of 2", "part 3 of 2"}, {"part 1 of 2", "part 1 of 4"}, {"targets //lib/a:a_test //lib/b:b_test", "targets "},
        {"kind whole", "kind required"},
    };
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_STR(test, question_refused(with(question_text, changes[index][0], changes[index][1])) ? "refused" : changes[index][1], "refused");
    }
    CHECK(test, buildask_question_read(with(question_text, "part 1 of 2", "part 3 of 3"), &seen_question));
    buildaskkit_question(&question);
    question.kind = BUILDASK_REQUIRED;
    CHECK(test, buildaskkit_write_question(&text, &question).len == 0u);
    question.required = buildaskkit_digest(0);
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    question.targets = core_str_from_cstr("//lib/a:a_test");
    CHECK(test, buildaskkit_write_question(&text, &question).len == 0u);
    question.targets.len = 0;
    question.modes = 0;
    CHECK(test, buildaskkit_write_question(&text, &question).len == 0u);
    question.modes = (BUILDASK_RELEASE | BUILDASK_SANITIZER | BUILDASK_FUZZ) + 1;
    CHECK(test, buildaskkit_write_question(&text, &question).len == 0u);
}

static bool answer_writes(void) {
    return buildaskkit_write_answer(&text, &answer).len > 0u;
}

static void t_a_text_has_its_longest_length(ctest_t *test) {
    static char letters[LONG_BYTES];
    memset(letters, 'a', sizeof letters);
    buildaskkit_question(&question);
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    for (size_t more = 0; more < 2u; more++) {
        question.project = (core_str_t){letters, BUILDASK_PROJECT_BYTES + more};
        CHECK(test, (buildaskkit_write_question(&text, &question).len > 0u) == (more == 0u));
        buildaskkit_full(&answer, &question);
        answer.reds[1].name = (core_str_t){letters, BUILDASK_NAME_BYTES + more};
        CHECK(test, answer_writes() == (more == 0u));
        buildaskkit_full(&answer, &question);
        answer.reds[1].text = (core_str_t){letters, BUILDASK_TEXT_BYTES + more};
        CHECK(test, answer_writes() == (more == 0u));
        buildaskkit_full(&answer, &question);
        answer.touched_names[1] = (core_str_t){letters, BUILDASK_NAME_BYTES + more};
        CHECK(test, answer_writes() == (more == 0u));
        buildaskkit_full(&answer, &question);
        answer.not_covered = (core_str_t){letters, BUILDASK_GAPS_BYTES + more};
        CHECK(test, answer_writes() == (more == 0u));
    }
    buildaskkit_full(&answer, &question);
    answer.reds[1].text.len = 0;
    CHECK(test, answer_writes());
    answer.reds[1].name.len = 0;
    CHECK(test, !answer_writes());
}

static void t_a_list_over_its_places_is_refused(ctest_t *test) {
    buildaskkit_order(&order);
    order.ended_count = BUILDASK_ENDED;
    CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
    CHECK(test, order_refused(with(core_buf_cstr(&text.into), "ended 64\n", "ended 65\ngone 1 edit 1\n")));
    buildaskkit_full(&answer, &order.question);
    CHECK(test, answer_writes());
    CHECK(test, answer_refused(with(core_buf_cstr(&text.into), "checks 64\n", "checks 65\n")));
    answer.check_count = BUILDASK_CHECKS + 1;
    CHECK(test, !answer_writes());
    order.ended_count = BUILDASK_ENDED + 1;
    CHECK(test, buildaskkit_write_order(&text, &order).len == 0u);
}

static void t_a_refused_record_leaves_the_buffer_as_it_was(ctest_t *test) {
    core_buf_t into;
    buildaskkit_order(&order);
    buildaskkit_full(&answer, &order.question);
    CHECK(test, core_buf_init(&into, small, sizeof small));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK(test, !buildask_order_write(&into, &order));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    CHECK(test, core_buf_init(&into, small, sizeof small));
    CHECK(test, !buildask_answer_write(&into, &answer));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "");
}

CTEST_SUITE("buildask_form", {"all_three_records_read_back_equal", t_all_three_records_read_back_equal},
            {"the_text_of_each_record_is_fixed", t_the_text_of_each_record_is_fixed},
            {"version_1_is_refused", t_version_1_is_refused},
            {"a_later_version_is_refused", t_a_later_version_is_refused},
            {"a_cut_text_and_a_longer_one_are_refused", t_a_cut_text_and_a_longer_one_are_refused},
            {"there_is_one_way_to_write_a_question", t_there_is_one_way_to_write_a_question},
            {"a_question_that_makes_no_sense_is_refused", t_a_question_that_makes_no_sense_is_refused},
            {"a_text_has_its_longest_length", t_a_text_has_its_longest_length},
            {"a_list_over_its_places_is_refused", t_a_list_over_its_places_is_refused},
            {"a_refused_record_leaves_the_buffer_as_it_was", t_a_refused_record_leaves_the_buffer_as_it_was})

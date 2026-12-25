#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/buildwork/catalog/buildwork_read.h"

enum { TEXT_ROOM = 40000, LONG_NAMES = 9000 };

static char text_room[TEXT_ROOM];
static char work_room[TEXT_ROOM];
static char names[LONG_NAMES + 1];
static core_buf_t text;
static core_buf_t scratch;
static buildask_question question;
static buildwork_asked asked;
static buildwork_asked changed;
static buildask_answer answer;
static buildwork_answered answered;

typedef struct refusal {
    const char *targets;
    uint8_t required;
    uint8_t image;
    uint8_t engine;
    uint8_t key;
    buildask_class engine_class;
    buildask_reason reason;
} refusal;

static buildask_digest digest(uint8_t seed) {
    return (buildask_digest){{seed}};
}

static void put_text(ctest_t *test) {
    CHECK(test, core_buf_init(&text, text_room, sizeof text_room) && core_buf_init(&scratch, work_room, sizeof work_room));
    CHECK(test, buildask_question_write(&text, &question));
}

static void put_question(const char *targets) {
    question = (buildask_question){.project = core_str_from_cstr("simple"), .targets = core_str_from_cstr(targets), .tree = digest(1),
                                    .against = digest(2), .required = digest(3), .engine = digest(4), .image = digest(5), .policy = digest(6),
                                    .part = 1, .parts = 1, .wall_limit_ms = 600000, .memory_limit_bytes = 8000000000, .kind = BUILDASK_FOLDER,
                                    .use = BUILDASK_LOOK, .modes = BUILDASK_RELEASE | BUILDASK_SANITIZER, .store = BUILDASK_STORE_ANY, .asker = digest(7)};
}

static void put_record(ctest_t *test, uint32_t targets) {
    asked = (buildwork_asked){.version = 900, .against = 900, .project = 1, .question_bytes = (uint16_t)core_buf_len(&text), .kind = (uint8_t)question.kind,
                               .use = (uint8_t)question.use, .modes = (uint8_t)question.modes, .part = (uint8_t)question.part,
                               .parts = (uint8_t)question.parts, .why = BUILDWORK_WHY_FOLDERS, .try = 1, .targets = targets};
    memcpy(asked.key, question.key.bytes, sizeof asked.key);
    memcpy(asked.tree, question.tree.bytes, sizeof asked.tree);
    memcpy(asked.required, question.required.bytes, sizeof asked.required);
    memcpy(asked.asker, question.asker.bytes, sizeof asked.asker);
    CHECK(test, sha256_of(core_buf_cstr(&text), core_buf_len(&text), asked.question));
    CHECK(test, buildwork_work_number(core_buf_str(&text), &scratch, &asked.work));
}

static bool fits(void) {
    return buildwork_text_fits(&asked, core_buf_str(&text), &scratch);
}

static void refuse_change_at(ctest_t *test, size_t place) {
    unsigned char bytes[sizeof asked];
    memcpy(bytes, &asked, sizeof bytes);
    bytes[place] ^= 1;
    memcpy(&changed, bytes, sizeof changed);
    CHECK(test, !buildwork_text_fits(&changed, core_buf_str(&text), &scratch));
}

static void t_the_text_and_the_fields_are_one_question(ctest_t *test) {
    static const size_t places[] = {
        offsetof(buildwork_asked, key),   offsetof(buildwork_asked, tree) + 31,      offsetof(buildwork_asked, question), offsetof(buildwork_asked, required),
        offsetof(buildwork_asked, asker), offsetof(buildwork_asked, question_bytes), offsetof(buildwork_asked, kind),     offsetof(buildwork_asked, use),
        offsetof(buildwork_asked, modes), offsetof(buildwork_asked, part),           offsetof(buildwork_asked, parts),    offsetof(buildwork_asked, fresh),
        offsetof(buildwork_asked, work),  offsetof(buildwork_asked, targets),
    };
    put_question("lib/ds/x:x_test lib/mod/y:y_fuzz");
    put_text(test);
    put_record(test, 4);
    CHECK(test, fits());
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) refuse_change_at(test, places[index]);
    asked.against = 0;
    CHECK(test, !fits());
    asked.against = 899;
    CHECK(test, fits());
    asked.targets = 2;
    CHECK(test, !fits());
}

static void t_a_fresh_question_against_nothing_says_so_in_both(ctest_t *test) {
    put_question("");
    question.kind = BUILDASK_WHOLE;
    question.against = digest(0);
    question.store = BUILDASK_STORE_NONE;
    put_text(test);
    put_record(test, 0);
    asked.against = 0;
    asked.fresh = 1;
    CHECK(test, fits());
    asked.fresh = 0;
    CHECK(test, !fits());
    asked.fresh = 1;
    asked.against = 900;
    CHECK(test, !fits());
}

static void put_long(ctest_t *test, size_t length) {
    memset(names, 'x', sizeof names);
    for (size_t place = 99; place < length; place += 100) names[place] = ' ';
    for (size_t place = 0; place < length; place += 100) {
        names[place] = (char)('a' + place / 2600);
        names[place + 1] = (char)('a' + place / 100 % 26);
    }
    names[length] = '\0';
    put_question(names);
    put_text(test);
}

static void t_a_text_above_8192_bytes_is_a_blob(ctest_t *test) {
    put_long(test, 7150);
    size_t around = core_buf_len(&text) - 7150;
    put_long(test, 8192 - around);
    put_record(test, 2 * (uint32_t)((8192 - around + 99) / 100));
    CHECK_EQ_U64(test, core_buf_len(&text), 8192);
    CHECK(test, fits());
    asked.question_bytes = 0;
    CHECK(test, !fits());
    put_long(test, 8193 - around);
    put_record(test, 2 * (uint32_t)((8193 - around + 99) / 100));
    CHECK_EQ_U64(test, asked.question_bytes, 8193);
    CHECK(test, !fits());
    asked.question_bytes = 0;
    CHECK(test, fits());
}

static void t_a_next_try_has_the_text_of_the_first_one(ctest_t *test) {
    put_question("lib/ds/x:x_test");
    put_text(test);
    put_record(test, 2);
    asked.try = 2;
    asked.first_try = 800;
    CHECK(test, !fits());
    asked.question_bytes = 0;
    CHECK(test, fits());
}

static uint64_t work_of(ctest_t *test) {
    uint64_t work = 0;
    put_text(test);
    CHECK(test, buildwork_work_number(core_buf_str(&text), &scratch, &work));
    return work;
}

static void t_two_agents_one_work(ctest_t *test) {
    static const char lines[] = "project simple\nkind folder\nmodes release+san\ntargets lib/ds/x:x_test\npart 1 of 1\n";
    uint64_t want = 0;
    put_question("lib/ds/x:x_test");
    CHECK(test, nameno_of(core_str_from_cstr(lines), &want));
    CHECK_EQ_U64(test, work_of(test), want);
    question.tree = digest(9);
    question.against = digest(10);
    question.required = digest(11);
    question.engine = digest(12);
    question.asker = digest(13);
    question.use = BUILDASK_LAND;
    question.store = BUILDASK_STORE_NONE;
    CHECK_EQ_U64(test, work_of(test), want);
}

static void t_other_work_has_another_number(ctest_t *test) {
    uint64_t numbers[6];
    put_question("lib/ds/x:x_test");
    numbers[0] = work_of(test);
    question.targets = core_str_from_cstr("lib/ds/y:y_test");
    numbers[1] = work_of(test);
    question.modes = BUILDASK_RELEASE;
    numbers[2] = work_of(test);
    question.kind = BUILDASK_PARENTS;
    numbers[3] = work_of(test);
    question.parts = 2;
    numbers[4] = work_of(test);
    question.project = core_str_from_cstr("other");
    numbers[5] = work_of(test);
    for (size_t index = 1; index < 6; index++) CHECK(test, numbers[index] != numbers[index - 1]);
}

static void t_no_work_without_a_question_or_room(ctest_t *test) {
    uint64_t work = 5;
    put_question("lib/ds/x:x_test");
    put_text(test);
    put_record(test, 2);
    CHECK(test, !buildwork_work_number(core_str_from_cstr("project simple\n"), &scratch, &work));
    CHECK_EQ_U64(test, work, 0);
    CHECK(test, core_buf_init(&scratch, work_room, 40));
    CHECK(test, !buildwork_work_number(core_buf_str(&text), &scratch, &work));
    CHECK(test, core_buf_init(&scratch, work_room, 40));
    CHECK(test, !fits());
}

static buildask_judged judge(ctest_t *test, const refusal *want) {
    const buildask_engine engines[1] = {{digest(want->engine), BUILDASK_QUICK}};
    put_question(want->targets);
    question.kind = BUILDASK_PARENTS;
    question.store = BUILDASK_STORE_NONE;
    if (want->required == 0) CHECK(test, sha256_of(question.targets.ptr, question.targets.len, question.required.bytes));
    put_text(test);
    buildask_rules rules = {.image = digest(want->image), .engines = engines, .engine_count = 1, .required = question.targets};
    answer = (buildask_answer){.key = question.key, .engine = question.engine, .verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE,
                               .engine_class = want->engine_class, .required = 2, .covered = 2, .stored = 2, .touched = 1};
    answer.key.bytes[0] ^= want->key;
    return buildask_judge(&answer, &question, &rules);
}

static void t_what_the_judge_says_of_a_fresh_build_can_be_recorded(ctest_t *test) {
    static const refusal refusals[] = {
        {"lib/ds/x:x_test", 0, 9, 4, 0, BUILDASK_QUICK, BUILDASK_OTHER_IMAGE},    {"lib/ds/x:x_test", 0, 5, 9, 0, BUILDASK_QUICK, BUILDASK_OTHER_ENGINE},
        {"lib/ds/x:x_test", 3, 5, 4, 0, BUILDASK_QUICK, BUILDASK_FEWER_TARGETS},  {"lib/ds/x:x_test", 0, 5, 4, 1, BUILDASK_QUICK, BUILDASK_OTHER_QUESTION},
        {"lib/ds/x:x_test", 0, 5, 4, 0, BUILDASK_JUDGE, BUILDASK_OTHER_CLASS},    {"", 0, 5, 4, 0, BUILDASK_QUICK, BUILDASK_NOTHING_REQUIRED},
        {"lib/ds/x:x_test", 0, 5, 4, 0, BUILDASK_QUICK, BUILDASK_NOT_FRESH},
    };
    for (size_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        buildask_judged judged = judge(test, &refusals[index]);
        CHECK_EQ_U64(test, judged.verdict, BUILDASK_NOT_PROVEN);
        CHECK_EQ_U64(test, judged.reason, refusals[index].reason);
        answered = (buildwork_answered){.key = {1}, .answer = {1}, .engine = {1}, .image = {1}, .asked = 1, .required = 2, .covered = 2, .stored = 2,
                                        .touched = 1, .project = 1, .verdict = (uint8_t)judged.verdict, .reason = (uint8_t)judged.reason, .level = 2,
                                        .engine_class = 1, .made = 1, .kind = 2, .use = 1, .fresh = 1, .tries = 1, .why = BUILDWORK_WHY_LANDING};
        CHECK(test, buildwork_answered_sound(&answered, (ev_bytes){.bytes = answered.key, .len = 0}));
    }
}

static uint64_t check_of(ctest_t *test, const char *name) {
    uint64_t check = 0;
    CHECK(test, buildwork_check_number(core_str_from_cstr("simple"), core_str_from_cstr(name), &check));
    return check;
}

static void t_the_name_in_a_red_is_project_and_target(ctest_t *test) {
    CHECK_EQ_U64(test, check_of(test, "lib/ds/x:x_test"), 6005917175831583741ULL);
    CHECK_EQ_U64(test, check_of(test, "lib/mod/y:y_fuzz"), 4799173318902402820ULL);
    CHECK_EQ_U64(test, check_of(test, "check:structure"), 4309990313378497860ULL);
}

static void t_a_name_has_at_most_160_bytes(ctest_t *test) {
    uint64_t check = 5;
    memset(names, 'x', sizeof names);
    CHECK(test, buildwork_check_number(core_str_from_cstr("simple"), (core_str_t){names, 153}, &check));
    CHECK(test, check != 0);
    CHECK(test, !buildwork_check_number(core_str_from_cstr("simple"), (core_str_t){names, 154}, &check));
    CHECK_EQ_U64(test, check, 0);
    CHECK(test, !buildwork_check_number(core_str_from_cstr(""), (core_str_t){names, 3}, &check));
    CHECK(test, !buildwork_check_number(core_str_from_cstr("simple"), core_str_from_cstr(""), &check));
}

CTEST_SUITE("buildwork_read_text",
            {"the_text_and_the_fields_are_one_question", t_the_text_and_the_fields_are_one_question},
            {"a_fresh_question_against_nothing_says_so_in_both", t_a_fresh_question_against_nothing_says_so_in_both},
            {"a_text_above_8192_bytes_is_a_blob", t_a_text_above_8192_bytes_is_a_blob},
            {"a_next_try_has_the_text_of_the_first_one", t_a_next_try_has_the_text_of_the_first_one},
            {"two_agents_one_work", t_two_agents_one_work},
            {"other_work_has_another_number", t_other_work_has_another_number},
            {"no_work_without_a_question_or_room", t_no_work_without_a_question_or_room},
            {"what_the_judge_says_of_a_fresh_build_can_be_recorded", t_what_the_judge_says_of_a_fresh_build_can_be_recorded},
            {"the_name_in_a_red_is_project_and_target", t_the_name_in_a_red_is_project_and_target},
            {"a_name_has_at_most_160_bytes", t_a_name_has_at_most_160_bytes})

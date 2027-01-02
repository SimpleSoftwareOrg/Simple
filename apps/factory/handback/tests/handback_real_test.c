#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/tests/handback_older.h"
#include "apps/factory/handback/tests/handback_plant.h"
#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

extern char *mkdtemp(char *template_name);

enum { REAL_PATH = 256, REAL_DIR_MODE = 448, REAL_LINES = 2, REAL_SHORT_MS = 500, REAL_LINK = 2 };

typedef struct real_place {
    char recorded[REAL_PATH];
    char work[REAL_PATH];
    uint64_t bytes;
} real_place;

static const char old_words[] = "/proc/self/exe";
enum { VIEWERS_IN_THE_RECORDED_FILE = 1, VIEWERS_GIVEN_BY_THE_CHECK = 1 };

static real_place place;
static handback_side seed;
static uint64_t seeded[HANDBACK_QUESTIONS + 1];
static posix_fs_t seed_files;
static handback_plan plan;
static evhandback_report report;

static bool run_all(const evhandback_program *program) {
    evhost_ran ran;
    evhost_rc result = EVHOST_OK;
    while (result == EVHOST_OK) result = program->run(program->context, &ran);
    return result == EVHOST_IDLE;
}

static bool seed_answers(const evhandback_program *program) {
    evhandback_answer answer;
    for (uint16_t question = HANDBACK_LEDGER; question <= HANDBACK_QUESTIONS; question++) {
        if (!program->look(program->context, question, &answer)) return false;
        seeded[question] = answer.value;
    }
    return true;
}

static bool seed_file(void) {
    evhandback_program program = handback_side_program(&seed);
    evhandback_open_args args = {.files = posix_fs_port(&seed_files), .file_name = core_str_from_cstr("events.raw"),
                                 .skip_rule = EVHOST_SKIP_NONE};
    evhandback_open_result opened;
    bool good = program.open(program.context, &args, &opened) == EVHOST_OK && run_all(&program);
    for (uint32_t index = 0; index < handback_today.input_count && good; index++) {
        good = program.push(program.context, &handback_today.inputs[index]) == EVHOST_OK && run_all(&program);
    }
    good = good && seed_answers(&program);
    program.close(program.context);
    return good;
}

static uint64_t file_bytes(void) {
    ports_kfs_t files = posix_fs_port(&seed_files);
    size_t bytes = 0;
    (void)files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){NULL, 0}, &bytes);
    return bytes;
}

static bool make_place(void) {
    const char *base = getenv("TMPDIR");
    memset(&place, 0, sizeof place);
    memset(&report, 0, sizeof report);
    (void)snprintf(place.recorded, sizeof place.recorded, "%s/handback-old-XXXXXX", base != NULL ? base : "/tmp");
    (void)snprintf(place.work, sizeof place.work, "%s/handback-new-XXXXXX", base != NULL ? base : "/tmp");
    if (mkdtemp(place.recorded) == NULL || mkdtemp(place.work) == NULL) return false;
    if (posix_fs_open(&seed_files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){place.recorded, REAL_DIR_MODE}) != PORTS_KFS_OK) return false;
    if (!handback_side_init(&seed, &factory_host) || !seed_file()) return false;
    place.bytes = file_bytes();
    return place.bytes > 0;
}

static evhandback_verdict check_with(const char *old_program, uint64_t least_records) {
    handback_paths paths = {.old_program = old_program, .source = place.recorded, .work = place.work,
                            .least_records = least_records};
    return handback_check(&plan, &paths, &report);
}

static bool mark_work(const char *name) {
    static char path[REAL_PATH + REAL_PATH];
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/%s", place.work, name);
    file = fopen(path, "w");
    return file != NULL && fclose(file) == 0;
}

static void inputs_do_work(ctest_t *test) {
    CHECK(test, make_place());
    CHECK_EQ_U64(test, seeded[HANDBACK_LEDGER], 1);
    CHECK_EQ_U64(test, seeded[HANDBACK_PRESSES], 1);
}

static void same_program(ctest_t *test) {
    CHECK(test, make_place());
    plan = handback_today;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, report.skipped, 0);
    CHECK(test, report.work_records > report.source_records);
    CHECK_EQ_U64(test, file_bytes(), place.bytes);
}

static void planted_kind(ctest_t *test) {
    CHECK(test, make_place());
    handback_plant_make(&plan, 0);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CANNOT_READ);
    CHECK_EQ_I64(test, report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, report.phase, EVHANDBACK_PHASE_OLD_OPEN);
    CHECK_EQ_U64(test, report.skipped_kind_count, 1);
    CHECK_EQ_U64(test, report.skipped_kinds[0].kind, handback_plant_kind());
    CHECK_EQ_U64(test, report.skipped_kinds[0].count, 1);
    CHECK_EQ_STR(test, report.skipped_kinds[0].system_name, "factory");
    CHECK_EQ_STR(test, handback_kind_name(plan.host->application, FACTORY_TASK, report.skipped_kinds[0].kind), "screen.planted");
}

static void listed_kind(ctest_t *test) {
    CHECK(test, make_place());
    handback_plant_make(&plan, 0);
    plan.skips = &handback_plant_skip;
    plan.skip_count = 1;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, report.skipped, 1);
    CHECK_EQ_U64(test, report.skipped_kinds[0].kind, handback_plant_kind());
}

static void other_answer(ctest_t *test) {
    CHECK(test, make_place());
    handback_plant_make(&plan, 1);
    plan.skips = &handback_plant_skip;
    plan.skip_count = 1;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_DIFFERENT);
    CHECK_EQ_U64(test, report.question, HANDBACK_PRESSES);
    CHECK_EQ_U64(test, report.new_value, report.old_value + 1);
}

static void older_with_open_projects(ctest_t *test) {
    CHECK(test, make_place() && mark_work("before"));
    plan = handback_today;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
}

static evhandback_verdict stopped(bool held, bool before) {
    if (!make_place() || (before && !mark_work("before"))) return EVHANDBACK_ARG;
    handback_plant_stop(&plan, held);
    return check_with(old_words, REAL_LINES);
}

static void older_with_a_closed_project(ctest_t *test) {
    CHECK_EQ_I64(test, stopped(false, true), EVHANDBACK_DIFFERENT);
    CHECK_EQ_U64(test, report.question, HANDBACK_LEDGER);
}

static void older_with_a_held_project(ctest_t *test) {
    CHECK_EQ_I64(test, stopped(true, true), EVHANDBACK_DIFFERENT);
    CHECK_EQ_U64(test, report.question, HANDBACK_LEDGER);
}

static void older_with_a_project_opened_again(ctest_t *test) {
    CHECK(test, make_place() && mark_work("before"));
    handback_plant_reopen(&plan);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
}

static void same_with_a_closed_project(ctest_t *test) {
    CHECK_EQ_I64(test, stopped(false, false), EVHANDBACK_CAN_GO_BACK);
}

static void same_with_a_held_project(ctest_t *test) {
    CHECK_EQ_I64(test, stopped(true, false), EVHANDBACK_CAN_GO_BACK);
}

static uint64_t skipped_of(uint16_t kind) {
    for (uint32_t row = 0; row < report.skipped_kind_count; row++) {
        if (report.skipped_kinds[row].kind == kind) return report.skipped_kinds[row].count;
    }
    return 0;
}

static uint64_t given_today(uint16_t kind) {
    uint64_t count = 0;
    for (uint32_t index = 0; index < handback_today.input_count; index++) count += handback_today.inputs[index].kind == kind ? 1u : 0u;
    return count;
}

static void missing_book(ctest_t *test) {
    evhandback_program program;
    evhandback_answer answer;
    evhandback_open_result opened;
    evhandback_open_args args = {.files = posix_fs_port(&seed_files), .file_name = core_str_from_cstr("events.raw"),
                                 .skip_rule = EVHOST_SKIP_NONE};
    CHECK(test, make_place());
    handback_plant_bookless(&plan);
    CHECK(test, handback_side_init(&seed, plan.host));
    program = handback_side_program(&seed);
    CHECK_EQ_I64(test, program.open(program.context, &args, &opened), EVHOST_OK);
    CHECK(test, run_all(&program));
    CHECK(test, program.look(program.context, HANDBACK_TASKS, &answer));
    CHECK(test, !program.look(program.context, HANDBACK_LEDGER, &answer));
    program.close(program.context);
}

static void older_without_holds_and_a_hold(ctest_t *test) {
    CHECK(test, make_place() && mark_work("older"));
    handback_plant_stop(&plan, true);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_DIFFERENT);
    CHECK_EQ_U64(test, report.question, HANDBACK_LEDGER);
    CHECK_EQ_U64(test, skipped_of(PROJECTS_HELD), 5);
    CHECK(test, strstr(handback_held_words(), "is held by a person") != NULL);
}

static void older_without_holds_and_a_lifted_hold(ctest_t *test) {
    CHECK(test, make_place() && mark_work("older"));
    handback_plant_lift(&plan);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, skipped_of(PROJECTS_HELD), 6);
}

static void older_with_a_run_of_today(ctest_t *test) {
    CHECK(test, make_place() && mark_work("older"));
    handback_plant_guarded(&plan);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, report.skipped_kind_count, 3);
    CHECK_EQ_U64(test, skipped_of(RUN_PATCH_GUARDED), 1);
    CHECK_EQ_U64(test, given_today(SCREEN_UI_VIEWER), VIEWERS_GIVEN_BY_THE_CHECK);
    CHECK_EQ_U64(test, skipped_of(SCREEN_UI_VIEWER), VIEWERS_IN_THE_RECORDED_FILE + VIEWERS_GIVEN_BY_THE_CHECK);
}

static void older_with_a_list_of_a_later_project(ctest_t *test) {
    CHECK(test, make_place() && mark_work("older"));
    handback_plant_list(&plan);
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, report.skipped_kind_count, 3);
    CHECK_EQ_U64(test, skipped_of(RUN_PROJECT_ISSUES), 1);
}

static void older_without_the_row(ctest_t *test) {
    CHECK(test, make_place() && mark_work("older"));
    handback_plant_guarded(&plan);
    plan.skip_count = 2;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_CANNOT_READ);
    CHECK_EQ_U64(test, skipped_of(RUN_PATCH_GUARDED), 1);
}

static void short_file(ctest_t *test) {
    CHECK(test, make_place());
    plan = handback_today;
    CHECK_EQ_I64(test, check_with(old_words, HANDBACK_LEAST_RECORDS), EVHANDBACK_NOT_PROVEN);
}

static void no_old_program(ctest_t *test) {
    CHECK(test, make_place());
    plan = handback_today;
    CHECK_EQ_I64(test, check_with("/nothing/here", REAL_LINES), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, check_with("/bin/true", REAL_LINES), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, check_with("/bin/cat", REAL_LINES), EVHANDBACK_ARG);
}

static void no_folder_twice(ctest_t *test) {
    static char same[REAL_PATH + REAL_LINK];
    handback_paths paths = {.old_program = old_words, .source = place.recorded, .work = same, .least_records = REAL_LINES};
    CHECK(test, make_place());
    plan = handback_today;
    (void)snprintf(same, sizeof same, "%s/", place.recorded);
    CHECK_EQ_I64(test, handback_check(&plan, &paths, &report), EVHANDBACK_ARG);
    CHECK_EQ_U64(test, file_bytes(), place.bytes);
}

static void whole_paths(ctest_t *test) {
    handback_paths paths = {.old_program = old_words, .source = place.recorded, .least_records = REAL_LINES};
    CHECK(test, make_place());
    CHECK_EQ_I64(test, chdir(place.recorded), 0);
    CHECK_EQ_I64(test, mkdir("tmp", REAL_DIR_MODE), 0);
    plan = handback_today;
    paths.work = place.work + 1;
    CHECK_EQ_I64(test, handback_check(&plan, &paths, &report), EVHANDBACK_ARG);
    paths.work = place.work;
    paths.source = place.recorded + 1;
    CHECK_EQ_I64(test, handback_check(&plan, &paths, &report), EVHANDBACK_ARG);
}

static int32_t next_descriptor(void) {
    int32_t descriptor = dup(STDERR_FILENO);
    (void)close(descriptor);
    return descriptor;
}

static void nothing_left(ctest_t *test) {
    int32_t before;
    handback_paths paths = {.old_program = "/usr/bin/yes", .source = place.recorded, .work = place.work,
                            .least_records = REAL_LINES};
    CHECK(test, make_place());
    plan = handback_today;
    before = next_descriptor();
    CHECK_EQ_I64(test, handback_check(&plan, &paths, &report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, waitpid(-1, NULL, WNOHANG), -1);
    CHECK_EQ_I64(test, next_descriptor(), before);
    CHECK(test, mark_work("hang"));
    paths.old_program = old_words;
    paths.answer_ms = REAL_SHORT_MS;
    CHECK_EQ_I64(test, handback_check(&plan, &paths, &report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, waitpid(-1, NULL, WNOHANG), -1);
    CHECK_EQ_I64(test, next_descriptor(), before);
}

static void bad_ending(ctest_t *test) {
    CHECK(test, make_place());
    CHECK(test, mark_work("fail"));
    plan = handback_today;
    CHECK_EQ_I64(test, check_with(old_words, REAL_LINES), EVHANDBACK_IO);
}

static void words_and_codes(ctest_t *test) {
    char name[] = "factory-handback";
    char check[] = "check";
    char old_program[] = "/proc/self/exe";
    char least[] = "2";
    char wrong[] = "2x";
    char *words[] = {name, check, old_program, place.recorded, place.work, least, NULL};
    CHECK(test, make_place());
    CHECK_EQ_I64(test, handback_main(&handback_today, 6, words), HANDBACK_CAN);
    CHECK_EQ_I64(test, handback_main(&handback_today, 5, words), HANDBACK_CANNOT);
    CHECK_EQ_I64(test, handback_main(&handback_today, 4, words), HANDBACK_USAGE);
    words[5] = wrong;
    CHECK_EQ_I64(test, handback_main(&handback_today, 6, words), HANDBACK_USAGE);
    handback_plant_make(&plan, 0);
    words[5] = least;
    CHECK_EQ_I64(test, handback_main(&plan, 6, words), HANDBACK_CANNOT);
}

static const ctest_case_t cases[] = {
    {"the_inputs_make_a_run_and_a_press", inputs_do_work},
    {"the_same_program_can_go_back_and_the_recorded_file_is_untouched", same_program},
    {"a_planted_kind_the_old_program_cannot_read_is_red_and_named", planted_kind},
    {"a_kind_that_may_be_skipped_is_counted_and_passes", listed_kind},
    {"a_skipped_kind_that_changes_an_answer_is_different", other_answer},
    {"without_the_book_of_projects_there_is_no_answer_about_the_ledger", missing_book},
    {"before_the_holds_it_is_refused_while_a_project_is_held", older_without_holds_and_a_hold},
    {"before_the_holds_it_goes_on_when_the_hold_is_lifted", older_without_holds_and_a_lifted_hold},
    {"before_the_marks_it_goes_on_after_a_run_of_today", older_with_a_run_of_today},
    {"the_list_of_a_later_project_may_be_skipped", older_with_a_list_of_a_later_project},
    {"before_the_marks_it_is_refused_without_their_row", older_without_the_row},
    {"an_older_program_may_come_back_while_every_project_is_open", older_with_open_projects},
    {"an_older_program_is_refused_when_a_project_is_closed", older_with_a_closed_project},
    {"an_older_program_is_refused_when_a_project_is_held", older_with_a_held_project},
    {"an_older_program_may_come_back_when_a_project_is_open_again", older_with_a_project_opened_again},
    {"a_program_that_obeys_may_come_back_to_a_closed_project", same_with_a_closed_project},
    {"a_program_that_obeys_may_come_back_to_a_held_project", same_with_a_held_project},
    {"a_file_with_too_few_records_proves_nothing", short_file},
    {"an_old_program_that_cannot_answer_is_never_a_yes", no_old_program},
    {"the_work_folder_is_never_the_recorded_one", no_folder_twice},
    {"a_path_that_is_not_whole_is_refused", whole_paths},
    {"an_old_program_that_hangs_leaves_nothing_behind", nothing_left},
    {"an_old_program_that_ends_badly_is_never_a_yes", bad_ending},
    {"words_and_exit_codes", words_and_codes},
};

static bool marked(const char *work, const char *name) {
    static char path[REAL_PATH + REAL_PATH];
    (void)snprintf(path, sizeof path, "%s/%s", work, name);
    return access(path, F_OK) == 0;
}

static int32_t serve_as_old(const char *work) {
    int32_t result;
    handback_plan old_plan = handback_today;
    if (marked(work, "before")) handback_plant_before(&old_plan);
    if (marked(work, "older")) handback_older_make(&old_plan);
    while (marked(work, "hang")) (void)pause();
    result = handback_serve(&old_plan, work);
    return marked(work, "fail") ? HANDBACK_CANNOT : result;
}

int main(int count, char **words) {
    if (count == 3 && strcmp(words[1], "serve") == 0) return serve_as_old(words[2]);
    return ctest_run(count, words, "handback_real", cases, sizeof cases / sizeof cases[0]);
}

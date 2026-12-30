#include <string.h>
#include <sys/stat.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { CHECK_DIR_MODE = 448, CHECK_BUFFER_BYTES = 8388608 + RAWFILE_COMMIT_BYTES };

static handback_side new_side;
static handback_peer old_side;
static posix_fs_t source_files;
static posix_fs_t work_files;
static evhandback_answers check_answers;
static _Alignas(8) unsigned char check_buffer[CHECK_BUFFER_BYTES];
static const uint16_t check_questions[HANDBACK_QUESTIONS] = {HANDBACK_LEDGER, HANDBACK_TASKS, HANDBACK_PRESSES};

static void fill_check(const handback_plan *plan, evhandback_config *config) {
    core_str_t name = core_str_from_cstr("events.raw");
    config->source_files = posix_fs_port(&source_files);
    config->source_name = name;
    config->work_files = posix_fs_port(&work_files);
    config->work_name = name;
    config->buffer = check_buffer;
    config->buffer_bytes = sizeof check_buffer;
    config->inputs = plan->inputs;
    config->input_count = plan->input_count;
    config->min_inputs = 1;
    config->again_count = plan->again_count;
    config->skip_kinds = plan->skips;
    config->skip_kind_count = plan->skip_count;
    config->questions = check_questions;
    config->question_count = HANDBACK_QUESTIONS;
}

static bool same_place(const handback_paths *paths) {
    struct stat source;
    struct stat work;
    if (stat(paths->source, &source) != 0 || stat(paths->work, &work) != 0) return true;
    return source.st_dev == work.st_dev && source.st_ino == work.st_ino;
}

static bool open_all(const handback_plan *plan, const handback_paths *paths) {
    if (*paths->old_program != '/' || *paths->source != '/' || *paths->work != '/') return false;
    if (posix_fs_open(&source_files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){paths->source, CHECK_DIR_MODE}) != PORTS_KFS_OK) return false;
    if (posix_fs_open(&work_files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){paths->work, CHECK_DIR_MODE}) != PORTS_KFS_OK) return false;
    return !same_place(paths) && handback_side_init(&new_side, plan->host) && handback_peer_start(&old_side, paths);
}

static void close_all(void) {
    handback_peer_end(&old_side);
    posix_fs_close(&work_files);
    posix_fs_close(&source_files);
}

static evhandback_verdict check_both(const handback_plan *plan, uint64_t least_records, evhandback_report *report) {
    evhandback_program new_program = handback_side_program(&new_side);
    evhandback_program old_program = handback_peer_program(&old_side);
    evhandback_config config = {.new_program = &new_program, .old_program = &old_program,
                                .min_source_records = least_records};
    fill_check(plan, &config);
    return evhandback_check(&config, &check_answers, report);
}

const char *handback_held_words(void) {
    return new_side.held;
}

evhandback_verdict handback_check(const handback_plan *plan, const handback_paths *paths, evhandback_report *report) {
    evhandback_verdict verdict = EVHANDBACK_ARG;
    memset(report, 0, sizeof *report);
    report->verdict = verdict;
    report->phase = EVHANDBACK_PHASE_ARGS;
    if (open_all(plan, paths)) verdict = check_both(plan, paths->least_records, report);
    close_all();
    if (verdict == EVHANDBACK_CAN_GO_BACK && !old_side.ended_well) verdict = EVHANDBACK_IO;
    report->verdict = verdict;
    return verdict;
}

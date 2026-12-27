#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_guard/run_guard.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/steps/steps.h"

enum { RUN = 1000, OTHER = 1001, NO_BASE = 1002, GUARD_AREA = 262144, GUARD_STEP = 131072, GUARD_JOURNAL = 2097152, FILL = 7, SECOND_US = 1000000 };

static const char LIST[] = "tools/scopes.toml\ttoml_lists limits.checked=shut\ntools/ci\tsealed\n";
static const char TOUCHES[] = "M 3 1 tools/scopes.toml\nM 1 0 lib/one.c\nA+x 9 0 tools/ci/run.sh\n";
static const char PLAIN[] = "M 1 0 lib/one.c\n";
static const char ASKED[] = "git-guardmirror0123456789abcdef0123456789abcdef01234567";
static const char MARKED[] = "owner tools/ci/run.sh\nreaders tools/scopes.toml\n";

static evtest_kit kit;
static run_table keep;
static run_ledger_state ledger;
static run_ledger_book book;
static run_guard_state guard;
static const char *stored;
static uint16_t more_files;
static const unsigned char *last;
static int64_t now_us;
static _Alignas(16) unsigned char area[GUARD_AREA];
static _Alignas(16) unsigned char scratch[RUN_KEEP_SCRATCH_BYTES + RUN_GUARD_SCRATCH_BYTES];
static _Alignas(16) unsigned char journal[GUARD_JOURNAL];
static unsigned char record[RUN_PATCH_READY_BYTES + PATCH_ROWS_BYTES];

static const ev_instance instances[] = {
    {.module = &run_keep_module, .state = &keep, .state_bytes = sizeof keep},
    {.module = &run_ledger_module, .state = &ledger, .state_bytes = sizeof ledger},
    {.module = &run_guard_module, .state = &guard, .state_bytes = sizeof guard},
};

static const ev_subsystem subsystem = {.name = "run", .catalog = &factory_run_catalog, .instances = instances, .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {RUN_PATCH_READY, &run_patch_ready_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
};

static const unsigned char *blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (stored == NULL || hash[0] != FILL) return NULL;
    *bytes = strlen(stored) & UINT32_MAX;
    return (const unsigned char *)stored;
}

static void put_rows(void) {
    memset(&book, 0, sizeof book);
    book.used = 3;
    for (uint32_t index = 0; index < book.used; index++) book.rows[index].run_id = (uint64_t)RUN + index;
    memcpy(book.rows[0].base, ASKED + 15, sizeof book.rows[0].base);
    memcpy(book.rows[1].base, ASKED + 15, sizeof book.rows[1].base);
}

static bool opened(const char *list) {
    evtest_config config = {.system_name = "factory", .subsystem = &subsystem, .module = "run.guard", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = GUARD_STEP, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0], .blobs = blob_of};
    memset(&keep, 0, sizeof keep);
    memset(&ledger, 0, sizeof ledger);
    memset(&guard, 0, sizeof guard);
    stored = list;
    more_files = 0;
    now_us = (int64_t)SECOND_US * SECOND_US;
    put_rows();
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK || evtest_kit_start(&kit, 1, now_us) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "run.ledger", &book, sizeof book) == EVTEST_OK;
}

static bool stepped(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = now_us, .stored = false};
    now_us += SECOND_US;
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static uint16_t rows_of(const char *rows) {
    uint16_t count = 0;
    for (; *rows != 0; rows++) {
        if (*rows == '\n') count++;
    }
    return count;
}

static bool ready(uint64_t run_id, const char *rows, uint8_t verdict) {
    run_patch_ready event = {.run_id = run_id, .bytes = 1, .verdict = verdict, .files = rows_of(rows) + more_files, .rows_bytes = strlen(rows) & UINT32_MAX};
    memcpy(record, &event, sizeof event);
    memcpy(record + sizeof event, rows, event.rows_bytes);
    return stepped(RUN_PATCH_READY, record, (uint32_t)sizeof event + event.rows_bytes);
}

static proc_output_stored output_of(uint64_t run_id) {
    proc_output_stored event = {.run_id = steps_id(run_id, STEPS_GUARD), .stream = PROC_STREAM_STDOUT};
    event.length = stored == NULL ? 1u : strlen(stored) & UINT32_MAX;
    event.hash[0] = FILL;
    return event;
}

static proc_exited exit_of(uint64_t run_id) {
    return (proc_exited){.run_id = steps_id(run_id, STEPS_GUARD), .stdout_chunks = 1, .term_kind = PROC_TERM_EXITED};
}

static bool ended(proc_exited event) {
    return stepped(RUN_PROC_EXITED, &event, sizeof event);
}

static bool heard(uint64_t run_id) {
    proc_output_stored event = output_of(run_id);
    return stepped(RUN_PROC_OUTPUT_STORED, &event, sizeof event);
}

static bool listed(uint64_t run_id) {
    return heard(run_id) && ended(exit_of(run_id));
}

static uint32_t sent(uint16_t kind) {
    uint32_t found = 0;
    last = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) continue;
        last = payload;
        found++;
    }
    return found;
}

static bool marked(uint64_t run_id, uint32_t files, const char *rows) {
    run_patch_guarded want = {.run_id = run_id, .list_bytes = sizeof LIST - 1u, .files = files, .owner_files = files / 2u,
                              .unread_files = more_files, .rows_bytes = strlen(rows) & UINT32_MAX};
    memcpy(record, &want, sizeof want);
    memcpy(record + sizeof want, rows, want.rows_bytes);
    if (sent(RUN_GUARD_CHECK) != 1u) return false;
    return evtest_output_is(&kit.bench, 1, &(evtest_expect){.kind = RUN_PATCH_GUARDED, .len = (uint32_t)sizeof want + want.rows_bytes, .payload = record});
}

static void t_a_good_patch_asks_for_the_list_of_its_base(ctest_t *test) {
    run_wanted want = {.run_id = steps_id(RUN, STEPS_GUARD), .task_id = RUN, .wall_limit_ms = RUN_GUARD_WALL_MS, .arg_count = 1,
                       .program_bytes = 9, .cwd_bytes = 6, .args_bytes = 41, .stream_mask = 3};
    CHECK(test, opened(LIST) && ready(RUN, TOUCHES, RUN_PATCH_GOOD));
    memcpy(record, &want, sizeof want);
    memcpy(record + sizeof want, ASKED, sizeof ASKED);
    CHECK(test, evtest_output_is(&kit.bench, 0, &(evtest_expect){.kind = RUN_WANTED, .len = (uint32_t)(sizeof want + sizeof ASKED), .payload = record}));
}

static void t_the_protected_files_are_named(ctest_t *test) {
    CHECK(test, opened(LIST) && ready(RUN, TOUCHES, RUN_PATCH_GOOD) && listed(RUN));
    CHECK(test, marked(RUN, 2, MARKED));
}

static void t_a_patch_without_them_says_none(ctest_t *test) {
    CHECK(test, opened(LIST) && ready(RUN, PLAIN, RUN_PATCH_GOOD) && listed(RUN));
    CHECK(test, marked(RUN, 0, ""));
}

static void t_files_without_a_row_are_said(ctest_t *test) {
    CHECK(test, opened(LIST));
    more_files = 2;
    CHECK(test, ready(RUN, TOUCHES, RUN_PATCH_GOOD) && listed(RUN));
    CHECK(test, marked(RUN, 2, MARKED));
}

static void t_a_list_that_cannot_be_read_asks_the_owner(ctest_t *test) {
    static const char cut[] = "tools/scopes.toml\tsealed\ntools/c";
    run_patch_guarded answer;
    CHECK(test, opened(cut) && ready(RUN, PLAIN, RUN_PATCH_GOOD) && listed(RUN));
    CHECK_EQ_U64(test, sent(RUN_PATCH_GUARDED), 1);
    if (last == NULL) return;
    memcpy(&answer, last, sizeof answer);
    CHECK_EQ_U64(test, answer.owner_files, 1);
}

static void t_two_runs_are_kept_apart(ctest_t *test) {
    CHECK(test, opened(LIST) && ready(RUN, TOUCHES, RUN_PATCH_GOOD) && ready(OTHER, PLAIN, RUN_PATCH_GOOD));
    CHECK(test, listed(RUN) && marked(RUN, 2, MARKED));
    CHECK(test, listed(OTHER) && marked(OTHER, 0, ""));
}

static bool nothing_said(void) {
    return sent(RUN_PATCH_GUARDED) == 0u;
}

static bool patched_again(void) {
    return ready(RUN, PLAIN, RUN_PATCH_GOOD) && heard(RUN) && ready(RUN, TOUCHES, RUN_PATCH_GOOD);
}

static void t_a_second_patch_of_a_run_takes_the_place_of_the_first(ctest_t *test) {
    CHECK(test, opened(LIST) && ready(OTHER, PLAIN, RUN_PATCH_GOOD) && patched_again());
    CHECK(test, ended(exit_of(RUN)) && nothing_said());
    CHECK(test, listed(RUN) && marked(RUN, 2, MARKED));
    CHECK_EQ_U64(test, guard.table.next, 2);
    CHECK(test, listed(OTHER) && marked(OTHER, 0, ""));
}

static void t_a_refused_patch_and_one_without_a_base_ask_nothing(ctest_t *test) {
    CHECK(test, opened(LIST) && ready(RUN, "", RUN_PATCH_EMPTY));
    CHECK_EQ_U64(test, sent(RUN_WANTED), 0);
    CHECK(test, ready(NO_BASE, PLAIN, RUN_PATCH_GOOD));
    CHECK_EQ_U64(test, sent(RUN_WANTED), 0);
}

static bool silent(proc_output_stored event) {
    if (!stepped(RUN_PROC_OUTPUT_STORED, &event, sizeof event) || !nothing_said()) return false;
    return ended(exit_of(steps_run(event.run_id))) && nothing_said();
}

static bool asked(void) {
    return opened(LIST) && ready(RUN, TOUCHES, RUN_PATCH_GOOD);
}

static void t_nothing_is_judged_before_the_program_ended(ctest_t *test) {
    CHECK(test, asked() && heard(RUN) && nothing_said());
    CHECK(test, ended(exit_of(RUN)) && marked(RUN, 2, MARKED));
}

static void t_a_list_in_two_pieces_says_nothing(ctest_t *test) {
    proc_output_stored rest;
    proc_exited end = exit_of(RUN);
    CHECK(test, asked() && heard(RUN) && nothing_said());
    rest = output_of(RUN);
    rest.index = 1;
    end.stdout_chunks = 2;
    CHECK(test, stepped(RUN_PROC_OUTPUT_STORED, &rest, sizeof rest) && nothing_said());
    CHECK(test, ended(end) && nothing_said());
}

static bool ends_silent(proc_exited end) {
    return asked() && heard(RUN) && ended(end) && nothing_said();
}

static void t_a_git_that_dies_in_the_middle_says_nothing(ctest_t *test) {
    proc_exited end = exit_of(RUN);
    end.exit_code = 1;
    CHECK(test, ends_silent(end));
    end = exit_of(RUN);
    end.term_kind = PROC_TERM_SIGNALED;
    end.signal = 9;
    CHECK(test, ends_silent(end));
    end = exit_of(RUN);
    end.output_truncated = 1;
    CHECK(test, ends_silent(end));
    end = exit_of(RUN);
    end.stdout_chunks = 0;
    CHECK(test, asked() && ended(end) && nothing_said());
}

static void t_other_output_and_a_list_that_is_too_long_say_nothing(ctest_t *test) {
    proc_output_stored event;
    CHECK(test, opened(LIST) && ready(RUN, TOUCHES, RUN_PATCH_GOOD));
    event = output_of(RUN);
    event.stream = PROC_STREAM_STDERR;
    CHECK(test, silent(event));
    event = output_of(RUN);
    event.run_id = steps_id(RUN, STEPS_HARVEST);
    CHECK(test, silent(event));
    event = output_of(RUN);
    event.length = RUN_GUARD_LIST_MAX + 1;
    CHECK(test, silent(event));
    CHECK_EQ_U64(test, sent(RUN_GUARD_CHECK), 0);
    CHECK(test, silent(output_of(OTHER)));
    stored = NULL;
    CHECK(test, silent(output_of(RUN)));
}

CTEST_SUITE("run_guard",
            {"a_good_patch_asks_for_the_list_of_its_base", t_a_good_patch_asks_for_the_list_of_its_base},
            {"the_protected_files_are_named", t_the_protected_files_are_named},
            {"a_patch_without_them_says_none", t_a_patch_without_them_says_none},
            {"files_without_a_row_are_said", t_files_without_a_row_are_said},
            {"a_list_that_cannot_be_read_asks_the_owner", t_a_list_that_cannot_be_read_asks_the_owner},
            {"nothing_is_judged_before_the_program_ended", t_nothing_is_judged_before_the_program_ended},
            {"a_list_in_two_pieces_says_nothing", t_a_list_in_two_pieces_says_nothing},
            {"a_git_that_dies_in_the_middle_says_nothing", t_a_git_that_dies_in_the_middle_says_nothing},
            {"two_runs_are_kept_apart", t_two_runs_are_kept_apart},
            {"a_second_patch_of_a_run_takes_the_place_of_the_first", t_a_second_patch_of_a_run_takes_the_place_of_the_first},
            {"a_refused_patch_and_one_without_a_base_ask_nothing", t_a_refused_patch_and_one_without_a_base_ask_nothing},
            {"other_output_and_a_list_that_is_too_long_say_nothing", t_other_output_and_a_list_that_is_too_long_say_nothing})

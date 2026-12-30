#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_PLAY_COURSES = 60,
    LOOPWORK_PLAY_STEPS = 60,
    LOOPWORK_PLAY_BESIDE_COURSES = 200,
    LOOPWORK_PLAY_READERS = 3,
    LOOPWORK_PLAY_RUN_STEP = 10,
    LOOPWORK_PLAY_ROUND_MS = 1000,
    LOOPWORK_PLAY_LONG_MS = 700000,
    LOOPWORK_PLAY_HOUR_MS = 3600000,
    LOOPWORK_PLAY_TWO_READERS = 10,
    LOOPWORK_PLAY_DEATHS = 10,
    LOOPWORK_PLAY_CLEARING = 40,
    LOOPWORK_PLAY_SHORT_DISK = 10,
    LOOPWORK_PLAY_FULL_DISK = 100,
    LOOPWORK_PLAY_SHIFT = 33
};

typedef struct loopwork_play_run {
    bool yes[LOOPWORK_PLAY_READERS];
    bool refused;
    bool person;
    bool published;
    bool queued;
    bool green;
} loopwork_play_run;

typedef struct loopwork_play_sum {
    uint32_t publishes;
    uint32_t queues;
    uint32_t kills;
    uint32_t clashes;
    uint32_t left;
    uint32_t wrong;
} loopwork_play_sum;

typedef void (*loopwork_play_act)(int64_t run);

static const char loopwork_play_settings[] =
    "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7,\"read_beside_check\":true";
static loopwork loopwork_play_work;
static loopstage loopwork_play_stage;
static loopwork_play_run loopwork_play_runs[LOOPSTAGE_RUNS];
static loopwork_play_sum loopwork_play_sums;
static uint64_t loopwork_play_dice;
static bool loopwork_play_beside;

static uint32_t loopwork_play_roll(uint32_t sides) {
    loopwork_play_dice = loopwork_play_dice * 6364136223846793005u + 1442695040888963407u;
    return (uint32_t)((loopwork_play_dice >> LOOPWORK_PLAY_SHIFT) % sides);
}

static size_t loopwork_play_place(int64_t run) {
    return (size_t)((run - LOOPSTAGE_FIRST_RUN) / LOOPWORK_PLAY_RUN_STEP) % LOOPSTAGE_RUNS;
}

static bool loopwork_play_open(void) {
    loopwork *work = &loopwork_play_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    memset(work->last_ms, 0, sizeof work->last_ms);
    memset(work->stuck_ms, 0, sizeof work->stuck_ms);
    memset(work->said_stuck, 0, sizeof work->said_stuck);
    work->ask_closed_from = 0;
    loopwork_play_stage.clearing = 0;
    return loopwork_open(work, &loopwork_play_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_play_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_play_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_play_answer(int64_t run, const char *word, const char *reader) {
    static char text[LOOPSTAGE_NAMED * 8];
    static char digest[LOOPSTAGE_NAMED * 8];
    static char name[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t patch;
    core_buf_t into;
    (void)core_buf_init(&patch, text, sizeof text);
    loopstage_patch_of(run, &patch);
    loopstage_keep_patch(&loopwork_play_stage, core_buf_cstr(&patch), digest);
    (void)core_buf_init(&into, name, sizeof name);
    looptext_put(&into, word);
    core_buf_put_char(&into, '.');
    core_buf_put_str(&into, looptext_cut_bytes(core_str_from_cstr(digest), LOOPSTAGE_NAMED));
    core_buf_put_char(&into, '.');
    looptext_put(&into, reader);
    looptext_put(&into, ".json");
    loopstage_answer_for(&loopwork_play_stage, run, core_buf_cstr(&into), &(loopstage_verdict){digest, word, reader});
}

static void loopwork_play_yes(int64_t run) {
    static const char *const readers[LOOPWORK_PLAY_READERS] = {"anna", "ben", "carla"};
    const uint32_t reader = loopwork_play_roll(LOOPWORK_PLAY_READERS);
    if (run == 0) return;
    loopwork_play_answer(run, "yes", readers[reader]);
    loopwork_play_runs[loopwork_play_place(run)].yes[reader] = true;
}

static void loopwork_play_no(int64_t run) {
    const loopbook_state state = loopwork_play_ticket()->state;
    if (run == 0 || loopwork_play_roll(2) == 0) return;
    loopwork_play_answer(run, "no", "dora");
    if (state == LOOPBOOK_WORKS || state == LOOPBOOK_READING || state == LOOPBOOK_YES) loopwork_play_runs[loopwork_play_place(run)].refused = true;
}

static void loopwork_play_death(int64_t run) {
    (void)run;
    loopwork_play_stage.dies_at = loopwork_play_stage.steps + 1u + loopwork_play_roll(LOOPWORK_PLAY_DEATHS);
}

static void loopwork_play_disk(int64_t run) {
    (void)run;
    loopwork_play_stage.disk_gb = loopwork_play_roll(2) == 0 ? LOOPWORK_PLAY_FULL_DISK : LOOPWORK_PLAY_SHORT_DISK;
    loopwork_play_stage.now += (int64_t)LOOPWORK_PLAY_HOUR_MS * loopwork_play_roll(5);
}

static void loopwork_play_person(int64_t run) {
    const size_t place = loopwork_play_place(run);
    if (run == 0 || loopwork_play_roll(4) != 0 || loopwork_play_stage.run[place].state != LOOPSTAGE_READY) return;
    loopwork_play_stage.run[place].state = LOOPSTAGE_PUBLISHED;
    loopwork_play_runs[place].person = true;
    loopwork_play_runs[place].published = true;
}

static void loopwork_play_factory(int64_t run) {
    static const char *const actions[] = {"start", "run", "again", "publish", "discard"};
    (void)run;
    loopwork_play_stage.end_state = loopwork_play_roll(3) == 0 ? "the agent did not start" : NULL;
    loopwork_play_stage.breaks_only = actions[loopwork_play_roll(sizeof actions / sizeof actions[0])];
    loopwork_play_stage.factory_code = loopwork_play_roll(3) == 0 ? 2 : 0;
    loopwork_play_stage.loses_publish = loopwork_play_roll(3) == 0;
}

static void loopwork_play_orders(int64_t run) {
    static const char orders[] = "{\"what\":\"retry\",\"issue\":7}\n{\"what\":\"yes\",\"issue\":7}\n{\"what\":\"go\"}\n";
    (void)run;
    if (loopwork_play_roll(4) == 0) loopstage_put(&loopwork_play_stage, "orders", orders);
}

static void loopwork_play_stop(int64_t run) {
    const ports_kfs_t home = simfs_port(&loopwork_play_stage.home.files);
    (void)run;
    if (loopwork_play_roll(6) == 0) loopstage_put(&loopwork_play_stage, "STOP", loopwork_play_roll(2) == 0 ? "x" : "starts: x");
    else (void)home.ops->remove(home.ctx, core_str_from_cstr("STOP"));
}

static void loopwork_play_box(const char **box, const char **said, uint32_t roll) {
    static const char *const boxes[] = {"exited:Exited (0) 1 second ago", "exited:Exited (0) 1 second ago", "exited:Exited (0) 1 second ago",
                                        "exited:Exited (1) 1 second ago", "exited:Exited (124) 1 second ago", ""};
    static const char *const words[] = {"CHECKS GREEN: 1\n", "CHECKS GREEN: 1\n", "no last word\n", "CHECKS RED: size\n", "CHECKS GREEN: 1\n", ""};
    *box = boxes[roll];
    *said = words[roll];
}

static void loopwork_play_check(int64_t run) {
    const uint32_t roll = loopwork_play_roll(6);
    if (run == 0 || loopwork_play_ticket()->state != LOOPBOOK_WORKS) return;
    if (strcmp(loopwork_play_stage.base_box, "") != 0) {
        loopwork_play_box(&loopwork_play_stage.base_box, &loopwork_play_stage.base_said, roll);
    } else if (strcmp(loopwork_play_stage.check_box, "") != 0) {
        loopwork_play_box(&loopwork_play_stage.check_box, &loopwork_play_stage.check_said, roll);
        loopwork_play_runs[loopwork_play_place(run)].green = roll < 2;
    }
}

static void loopwork_play_restart(int64_t run) {
    (void)run;
    if (loopwork_play_roll(3) == 0) (void)loopwork_play_open();
}

static void loopwork_play_beside_something(void) {
    static const loopwork_play_act acts[] = {loopwork_play_yes,     loopwork_play_yes,   loopwork_play_yes,    loopwork_play_no,    loopwork_play_death,
                                             loopwork_play_check,   loopwork_play_check, loopwork_play_check,  loopwork_play_check, loopwork_play_disk,
                                             loopwork_play_restart, loopwork_play_stop,  loopwork_play_orders, loopwork_play_stop,  loopwork_play_person};
    const loopwork_play_act act = acts[loopwork_play_roll(sizeof acts / sizeof acts[0])];
    act(loopwork_play_ticket()->run);
}

static void loopwork_play_something(void) {
    static const loopwork_play_act acts[] = {loopwork_play_yes,     loopwork_play_yes,    loopwork_play_no,   loopwork_play_death,
                                             loopwork_play_disk,    loopwork_play_person, loopwork_play_stop, loopwork_play_stop,
                                             loopwork_play_factory, loopwork_play_orders, loopwork_play_yes};
    const loopwork_play_act act = acts[loopwork_play_roll(sizeof acts / sizeof acts[0])];
    act(loopwork_play_ticket()->run);
}

static bool loopwork_play_may(const loopwork_play_run *run) {
    uint32_t names = 0;
    if (loopwork_play_beside && !run->green) return false;
    for (size_t reader = 0; reader < LOOPWORK_PLAY_READERS; reader++) names += run->yes[reader] ? 1u : 0u;
    return !run->refused && names >= (loopwork_play_stage.guard_code != 0 ? 2u : 1u);
}

static void loopwork_play_judge(void) {
    for (size_t place = 0; place < loopwork_play_stage.runs; place++) {
        const loopstage_run *now = &loopwork_play_stage.run[place];
        loopwork_play_run *before = &loopwork_play_runs[place];
        const bool publishes = now->state == LOOPSTAGE_PUBLISHED && !before->published;
        const bool queues = now->queued && !before->queued;
        if (publishes) loopwork_play_sums.publishes++;
        if (queues) loopwork_play_sums.queues++;
        if ((publishes || queues) && !loopwork_play_may(before)) loopwork_play_sums.wrong++;
        before->published = before->published || publishes;
        before->queued = now->queued;
    }
}

static bool loopwork_play_revives(void) {
    if (!loopstage_is_dead(&loopwork_play_stage)) return true;
    loopwork_play_sums.kills++;
    loopwork_play_stage.dies_at = 0;
    return loopstage_revive(&loopwork_play_stage) && loopwork_play_open();
}

static bool loopwork_play_course(uint64_t course) {
    bool good;
    loopwork_play_dice = course * 7919u + 13u;
    memset(loopwork_play_runs, 0, sizeof loopwork_play_runs);
    loopstage_init(&loopwork_play_stage);
    loopwork_play_stage.guard_code = loopwork_play_roll(2) == 0 ? 0 : LOOPWORK_PLAY_TWO_READERS;
    if (loopwork_play_beside) loopstage_add_settings(&loopwork_play_stage, loopwork_play_settings);
    loopwork_play_stage.clears_for = LOOPWORK_PLAY_CLEARING * loopwork_play_roll(2);
    good = loopwork_play_open();
    for (uint32_t step = 0; good && step < LOOPWORK_PLAY_STEPS; step++) {
        if (loopwork_play_beside) loopwork_play_beside_something();
        else loopwork_play_something();
        loopwork_play_stage.now += LOOPWORK_PLAY_ROUND_MS + (int64_t)LOOPWORK_PLAY_LONG_MS * loopwork_play_roll(2);
        loopwork_round(&loopwork_play_work);
        loopwork_play_judge();
        good = loopwork_play_revives();
    }
    loopwork_play_sums.clashes += loopwork_play_stage.counts.clashes;
    loopwork_play_sums.left += loopwork_play_stage.counts.left;
    return good;
}

static void nothing_goes_out_without_its_yes_or_after_a_no(ctest_t *test) {
    loopwork_play_beside = false;
    loopwork_play_sums = (loopwork_play_sum){0};
    for (uint64_t course = 0; course < LOOPWORK_PLAY_COURSES; course++) CHECK(test, loopwork_play_course(course));
    CHECK_EQ_U64(test, loopwork_play_sums.wrong, 0);
    CHECK_EQ_U64(test, loopwork_play_sums.clashes, 0);
    CHECK(test, loopwork_play_sums.left > 0);
    CHECK(test, loopwork_play_sums.publishes > LOOPWORK_PLAY_COURSES / 4);
    CHECK(test, loopwork_play_sums.queues > LOOPWORK_PLAY_COURSES / 4);
    CHECK(test, loopwork_play_sums.kills > LOOPWORK_PLAY_COURSES);
}

static void nothing_goes_out_without_a_yes_and_a_green_check_in_any_order(ctest_t *test) {
    loopwork_play_beside = true;
    loopwork_play_sums = (loopwork_play_sum){0};
    for (uint64_t course = 0; course < LOOPWORK_PLAY_BESIDE_COURSES; course++) CHECK(test, loopwork_play_course(course));
    CHECK_EQ_U64(test, loopwork_play_sums.wrong, 0);
    CHECK_EQ_U64(test, loopwork_play_sums.clashes, 0);
    CHECK(test, loopwork_play_sums.left > 0);
    CHECK(test, loopwork_play_sums.publishes > LOOPWORK_PLAY_BESIDE_COURSES / 8);
    CHECK(test, loopwork_play_sums.queues > LOOPWORK_PLAY_BESIDE_COURSES / 8);
    CHECK(test, loopwork_play_sums.kills > LOOPWORK_PLAY_BESIDE_COURSES / 4);
}

CTEST_SUITE("loopwork_play", {"nothing_goes_out_without_its_yes_or_after_a_no", nothing_goes_out_without_its_yes_or_after_a_no},
            {"nothing_goes_out_without_a_yes_and_a_green_check_in_any_order", nothing_goes_out_without_a_yes_and_a_green_check_in_any_order})

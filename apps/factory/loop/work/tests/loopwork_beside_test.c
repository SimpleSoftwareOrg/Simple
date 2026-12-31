#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_BESIDE_ROUNDS = 6, LOOPWORK_BESIDE_ROUND_MS = 1000, LOOPWORK_BESIDE_LONG_MS = 60000, LOOPWORK_BESIDE_TWO = 10 };

static const char loopwork_beside_box[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
static const char loopwork_beside_on[] =
    "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7,\"read_beside_check\":true";
static const char loopwork_beside_green[] = "exited:Exited (0) 1 second ago";
static const char loopwork_beside_red[] = "exited:Exited (1) 1 second ago";
static loopwork loopwork_beside_work;
static loopstage loopwork_beside_stage;
static char loopwork_beside_digest[65];

static const loopbook_ticket *loopwork_beside_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_beside_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static bool loopwork_beside_open(void) {
    loopwork *work = &loopwork_beside_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    memset(work->last_ms, 0, sizeof work->last_ms);
    return loopwork_open(work, &loopwork_beside_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_beside_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_beside_stage.now += LOOPWORK_BESIDE_ROUND_MS;
        loopwork_round(&loopwork_beside_work);
    }
}

static uint32_t loopwork_beside_count(loopstage_files *files, const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT * 4];
    const ports_kfs_t port = simfs_port(&files->files);
    size_t length = 0;
    uint32_t count = 0;
    core_str_t rest;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return 0;
    rest = (core_str_t){text, length};
    while (core_str_split_once(rest, core_str_from_cstr(words), NULL, &rest)) count++;
    return count;
}

static uint32_t loopwork_beside_journal(const char *words) {
    return loopwork_beside_count(&loopwork_beside_stage.home, "journal.jsonl", words);
}

static uint32_t loopwork_beside_asks(const char *words) {
    return loopwork_beside_count(&loopwork_beside_stage.home, "asks.log", words);
}

static uint32_t loopwork_beside_request(const char *words) {
    return loopwork_beside_count(&loopwork_beside_stage.readings[0], "request.json", words);
}

static bool loopwork_beside_begin(const char *settings) {
    static char text[LOOPSTAGE_TEXT];
    core_buf_t patch;
    loopstage_init(&loopwork_beside_stage);
    loopstage_add_settings(&loopwork_beside_stage, settings);
    if (!loopwork_beside_open()) return false;
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    (void)core_buf_init(&patch, text, sizeof text);
    loopstage_patch_of(loopwork_beside_ticket()->run, &patch);
    loopstage_keep_patch(&loopwork_beside_stage, core_buf_cstr(&patch), loopwork_beside_digest);
    loopwork_beside_stage.places = 0;
    return loopwork_beside_ticket()->state == LOOPBOOK_WORKS;
}

static void loopwork_beside_say(const char *word) {
    loopstage_say(&loopwork_beside_stage, loopwork_beside_ticket()->run, loopwork_beside_digest, word);
}

static void loopwork_beside_ends_green(void) {
    loopwork_beside_stage.check_box = loopwork_beside_green;
    loopwork_beside_stage.check_said = "CHECKS GREEN: 3\n";
}

static void loopwork_beside_ends_red(void) {
    loopwork_beside_stage.check_box = loopwork_beside_red;
    loopwork_beside_stage.check_said = "size: exit 1 | over\nCHECKS RED: size\n";
}

static void loopwork_beside_base_is_green(void) {
    loopwork_beside_stage.base_box = loopwork_beside_green;
    loopwork_beside_stage.base_said = "CHECKS GREEN: 1\n";
}

static void a_reading_is_asked_while_the_check_runs(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    CHECK_EQ_U64(test, loopwork_beside_asks("READ #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("\"check\":\"still running\"}"), 1);
    loopwork_beside_ends_green();
    loopwork_beside_rounds(1);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_beside_asks("READ #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("CHECKS GREEN: 3"), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("\"check\":\"green\""), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
}

static void without_the_setting_the_reading_waits_for_the_check(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_box));
    CHECK_EQ_U64(test, loopwork_beside_asks("READ #7 "), 0);
    loopwork_beside_ends_green();
    loopwork_beside_rounds(1);
    CHECK_EQ_U64(test, loopwork_beside_asks("READ #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("\"check\":"), 0);
    CHECK_EQ_U64(test, loopwork_beside_journal("\"beside\""), 0);
}

static void an_early_yes_waits_for_green(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_say("yes");
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_beside_journal("\"what\":\"kept\""), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
    CHECK(test, loopwork_beside_open());
    loopwork_beside_rounds(2);
    CHECK_EQ_U64(test, loopwork_beside_journal("\"what\":\"kept\""), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
    loopwork_beside_ends_green();
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 1);
}

static void a_red_check_takes_the_question_back(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_say("yes");
    loopwork_beside_ends_red();
    loopwork_beside_rounds(1);
    loopwork_beside_base_is_green();
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK(test, loopwork_beside_open());
    loopwork_beside_rounds(1);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_NO);
    CHECK_EQ_U64(test, loopwork_beside_asks("BACK #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("\"taken_back\":true"), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("\"check\":\"red\""), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("CHECKS RED: size"), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
    CHECK_EQ_U64(test, loopwork_beside_journal("\"what\":\"started\""), 1);
}

static void a_check_without_an_answer_is_not_green(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_say("yes");
    loopwork_beside_stage.check_box = "exited:Exited (124) 1 second ago";
    loopwork_beside_stage.check_said = "CHECKS GREEN: 3\n";
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_beside_asks("BACK #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_request("ended without a green answer"), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
}

static void a_lost_check_begins_again(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_say("yes");
    loopwork_beside_stage.check_box = "";
    CHECK(test, loopwork_beside_open());
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.checks, 2);
    CHECK_EQ_U64(test, loopwork_beside_asks("READ #7 "), 1);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
}

static void a_no_ends_the_check_and_starts_one_try(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_stage.note = "the name is wrong";
    loopwork_beside_say("no");
    loopwork_beside_rounds(2);
    CHECK(test, loopwork_beside_open());
    loopwork_beside_rounds(2);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_NO);
    CHECK(test, strcmp(loopwork_beside_stage.check_box, "") == 0);
    CHECK_EQ_U64(test, loopwork_beside_journal("the name is wrong"), 1);
    loopwork_beside_stage.places = 1;
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_beside_journal("\"what\":\"started\""), 2);
    CHECK_EQ_U64(test, loopwork_beside_ticket()->nos, 1);
    CHECK_EQ_U64(test, loopwork_beside_asks("BACK #7 "), 0);
}

static void a_no_and_a_red_check_are_one_no(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_stage.note = "the name is wrong";
    loopwork_beside_ends_red();
    loopwork_beside_rounds(1);
    loopwork_beside_base_is_green();
    loopwork_beside_say("no");
    loopwork_beside_rounds(2);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_NO);
    CHECK_EQ_U64(test, loopwork_beside_ticket()->nos, 1);
    CHECK_EQ_U64(test, loopwork_beside_journal("the name is wrong\\u000aThe checks of this patch are red too:\\u000a"), 1);
    CHECK_EQ_U64(test, loopwork_beside_journal("CHECKS RED: size"), 1);
}

static void two_readers_are_two_beside_the_check_too(ctest_t *test) {
    loopstage_init(&loopwork_beside_stage);
    loopstage_add_settings(&loopwork_beside_stage, loopwork_beside_on);
    loopwork_beside_stage.guard_code = LOOPWORK_BESIDE_TWO;
    CHECK(test, loopwork_beside_open());
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_beside_asks("TWO READERS"), 1);
    loopwork_beside_say("yes");
    loopwork_beside_ends_green();
    loopwork_beside_rounds(LOOPWORK_BESIDE_ROUNDS);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.publishes, 0);
}

static void what_a_person_published_waits_for_the_check(ctest_t *test) {
    CHECK(test, loopwork_beside_begin(loopwork_beside_on));
    loopwork_beside_say("yes");
    loopwork_beside_stage.run[0].state = LOOPSTAGE_PUBLISHED;
    for (uint32_t round = 0; round < LOOPWORK_BESIDE_ROUNDS; round++) {
        loopwork_beside_stage.now += LOOPWORK_BESIDE_LONG_MS;
        loopwork_round(&loopwork_beside_work);
    }
    CHECK_EQ_U64(test, loopwork_beside_stage.counts.queues, 0);
    CHECK_EQ_I64(test, loopwork_beside_ticket()->state, LOOPBOOK_WORKS);
}

CTEST_SUITE("loopwork_beside", {"a_reading_is_asked_while_the_check_runs", a_reading_is_asked_while_the_check_runs},
            {"without_the_setting_the_reading_waits_for_the_check", without_the_setting_the_reading_waits_for_the_check},
            {"an_early_yes_waits_for_green", an_early_yes_waits_for_green}, {"a_red_check_takes_the_question_back", a_red_check_takes_the_question_back},
            {"a_check_without_an_answer_is_not_green", a_check_without_an_answer_is_not_green}, {"a_lost_check_begins_again", a_lost_check_begins_again},
            {"a_no_ends_the_check_and_starts_one_try", a_no_ends_the_check_and_starts_one_try},
            {"a_no_and_a_red_check_are_one_no", a_no_and_a_red_check_are_one_no},
            {"two_readers_are_two_beside_the_check_too", two_readers_are_two_beside_the_check_too},
            {"what_a_person_published_waits_for_the_check", what_a_person_published_waits_for_the_check})

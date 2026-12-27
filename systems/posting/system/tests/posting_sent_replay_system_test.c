#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { SENT_REPLAY_BOT = 1, SENT_REPLAY_FLAGS = 3, SENT_REPLAY_ALL = 15 };

static const char sent_replay_live[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const posting_book_sent *sent_replay_online(void) {
    static const posting_book_sent none = {0};
    const posting_book_sent *sent = posting_book_sent_online(posting_bench_content(approval_kit_bench())->pubs, approval_kit_post()->post_id);
    return sent == NULL ? &none : sent;
}

static void sent_replay_change(ctest_t *test) {
    approval_kit_name(test, "Summer Show");
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    approval_kit_move_place(test);
}

static void sent_replay_send(ctest_t *test) {
    approval_kit_open(test, SENT_REPLAY_BOT, SENT_REPLAY_FLAGS);
    approval_kit_name(test, "Winter Show");
    approval_kit_schedule(test, SENT_REPLAY_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, sent_replay_live);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_sent_replay_gives_the_same_values(ctest_t *test) {
    posting_book_sent before;
    uint8_t title[SHA256_BYTES];
    sent_replay_send(test);
    before = *sent_replay_online();
    sent_replay_change(test);
    CHECK_EQ_U64(test, before.known, SENT_REPLAY_ALL);
    CHECK_EQ_I64(test, before.start_utc, APPROVAL_KIT_START);
    CHECK(test, sha256_of("Winter Show", 11, title) && memcmp(before.title_hash, title, sizeof title) == 0);
    CHECK(test, memcmp(sent_replay_online(), &before, sizeof before) == 0);
    approval_kit_restart(test);
    CHECK(test, memcmp(sent_replay_online(), &before, sizeof before) == 0);
}

CTEST_SUITE("posting_sent_replay", {"gives_the_same_values", t_sent_replay_gives_the_same_values})

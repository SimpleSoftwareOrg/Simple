#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { SAME_STORY = 16, SAME_SHOWN = 12 };

static const char SAME_LETTERS[] = "clfxyearwpmHEPkzCDTOSYIALVdGU";

typedef struct same_side {
    posting_book_out out;
    const uint8_t *pub_id;
} same_side;

static uint32_t same_compared;
static uint32_t same_differs;
static uint32_t same_seen[POSTING_BOOK_OUT_ONLINE + 1];

static const pub_follow_state *same_follow(void) {
    uint32_t bytes = 0;
    const uint16_t selector = evplan_selector_named(&approval_kit_bench()->plan, 0, "editorial.pub_follow");
    return evplan_state(&approval_kit_bench()->plan, 0, selector, &bytes);
}

static posting_book_out same_of_live(const publications_record *record) {
    const pub_follow_state *follow = same_follow();
    if (pub_follow_mark_for(follow, record->pub_id, record->channel) != NULL) return POSTING_BOOK_OUT_NONE;
    if (pub_follow_deletion_waits(follow, record->pub_id, record->channel) ||
        pub_follow_deletion_lost(follow, record->pub_id, record->channel)) return POSTING_BOOK_OUT_LEAVING;
    return POSTING_BOOK_OUT_ONLINE;
}

static bool same_has_a_call(const publications_record *record) {
    const walk_call *call = &walk_now()->call;
    char name[WALK_HEX];
    walk_hex(record->pub_id, name);
    if (walk_open_loss(name) != NULL) return true;
    return call->is_open != 0 && call->method != WALK_DELETE && strcmp(call->pub_id, name) == 0;
}

static posting_book_out same_of_record(const publications_record *record) {
    if (record->state == EDITORIAL_PUB_LIVE_STATE) return same_of_live(record);
    if (record->due_utc == 0 || record->state == EDITORIAL_PUB_FAILED_STATE) return POSTING_BOOK_OUT_NONE;
    if (record->state == EDITORIAL_PUB_UNKNOWN_STATE) return POSTING_BOOK_OUT_MAYBE;
    if (record->state == EDITORIAL_PUB_WAITS_PERSON_STATE && record->reason != EDITORIAL_WAIT_DESK_CONTENT) return POSTING_BOOK_OUT_MAYBE;
    return same_has_a_call(record) ? POSTING_BOOK_OUT_MAYBE : POSTING_BOOK_OUT_NONE;
}

static same_side same_from_publications(const posts_entry *entry) {
    const publications_book *pubs = posting_bench_pubs(approval_kit_bench());
    same_side side = {.out = POSTING_BOOK_OUT_NONE};
    for (uint32_t index = 0; index < pubs->count; index++) {
        const publications_record *record = &pubs->records[index];
        if (record->channel != entry->channel || memcmp(record->post_id, entry->post_id, sizeof entry->post_id) != 0) continue;
        if (same_of_record(record) <= side.out) continue;
        side.out = same_of_record(record);
        side.pub_id = record->pub_id;
    }
    return side;
}

static const posts_entry *same_post(void) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    char own[WALK_HEX];
    char name[WALK_HEX];
    walk_name_post(own);
    for (uint32_t index = 0; index < posts->count; index++) {
        walk_hex(posts->entries[index].post_id, name);
        if (strcmp(own, name) == 0) return &posts->entries[index];
    }
    return NULL;
}

static bool same_message(const posting_book_answer *kept, const same_side *other) {
    if (kept->pub == NULL || kept->out != POSTING_BOOK_OUT_ONLINE) return true;
    if (memcmp(kept->pub->pub_id, other->pub_id, EDITORIAL_ID_BYTES) != 0) return false;
    if (!pub_follow_deletion_refused(same_follow(), other->pub_id, kept->pub->channel)) return true;
    return kept->pub->deletion == POSTING_BOOK_DELETION_REFUSED;
}

static void same_compare(const char *story) {
    const posts_entry *entry = same_post();
    posting_book_answer kept;
    same_side other;
    if (entry == NULL) return;
    kept = posting_book_out_of(posting_bench_content(approval_kit_bench())->pubs,
                               &(posting_book_question){.post_id = entry->post_id, .channel = entry->channel});
    other = same_from_publications(entry);
    same_compared++;
    same_seen[kept.out]++;
    if (kept.out == other.out && same_message(&kept, &other)) return;
    if (same_differs++ < SAME_SHOWN) (void)printf("same: %s: content %d, publications %d\n", story, (int)kept.out, (int)other.out);
}

static void same_one_more(ctest_t *test, const char *start) {
    char story[SAME_STORY];
    for (size_t index = 0; SAME_LETTERS[index] != 0; index++) {
        (void)snprintf(story, sizeof story, "%s%c", start, SAME_LETTERS[index]);
        if (!walk_play(test, story)) continue;
        same_compare(story);
        walk_settle(test);
        same_compare(story);
    }
}

static void same_from(ctest_t *test, const char *const *starts, size_t count) {
    same_compared = 0;
    same_differs = 0;
    memset(same_seen, 0, sizeof same_seen);
    for (size_t index = 0; index < count; index++) same_one_more(test, starts[index]);
    (void)printf("same: %s: %u compared, none %u, maybe %u, leaving %u, online %u\n", starts[0], same_compared, same_seen[POSTING_BOOK_OUT_NONE],
                 same_seen[POSTING_BOOK_OUT_MAYBE], same_seen[POSTING_BOOK_OUT_LEAVING], same_seen[POSTING_BOOK_OUT_ONLINE]);
    CHECK_EQ_U64(test, same_differs, 0);
    CHECK(test, same_compared > 20);
}

static void t_same_from_the_start(ctest_t *test) {
    static const char *const STARTS[] = {"", "c", "f", "y", "x"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_lost_post(ctest_t *test) {
    static const char *const STARTS[] = {"xx", "xl", "xw"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_lost_post_and_a_new_text(ctest_t *test) {
    static const char *const STARTS[] = {"xea", "xS"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_post_online(ctest_t *test) {
    static const char *const STARTS[] = {"l", "le", "lm", "lH", "lk"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_deletion(ctest_t *test) {
    static const char *const STARTS[] = {"lw", "lwc", "lwf", "lwx", "lwl"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_deletion_nobody_can_make(ctest_t *test) {
    static const char *const STARTS[] = {"lwfe", "lwfea", "lDw", "lVw", "nlw"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_after_a_second_withdrawal(ctest_t *test) {
    static const char *const STARTS[] = {"lwDw", "lwDwe", "leacw", "leacwDw", "leacwDwe"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_new_text(ctest_t *test) {
    static const char *const STARTS[] = {"lea", "leac", "leaf", "leax", "leay"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_a_second_new_text(ctest_t *test) {
    static const char *const STARTS[] = {"leal", "lealea", "leafea", "leaxea", "leaxT"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_with_another_destination(ctest_t *test) {
    static const char *const STARTS[] = {"lV", "leV", "leVa", "leaV", "leaVT"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_without_a_destination(ctest_t *test) {
    static const char *const STARTS[] = {"ld", "lead", "ldea", "ldwU", "ldw"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_on_a_channel_that_cannot_change(ctest_t *test) {
    static const char *const STARTS[] = {"nl", "nle", "nlea", "nleax", "nlwea"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

static void t_same_on_a_channel_worked_by_hand(ctest_t *test) {
    static const char *const STARTS[] = {"lI", "lIea", "lIw", "leIa", "lIK"};
    same_from(test, STARTS, sizeof STARTS / sizeof STARTS[0]);
}

CTEST_SUITE("posting_walk_same_answer",
            {"from_the_start", t_same_from_the_start},
            {"with_a_lost_post", t_same_with_a_lost_post},
            {"with_a_lost_post_and_a_new_text", t_same_with_a_lost_post_and_a_new_text},
            {"with_a_post_online", t_same_with_a_post_online},
            {"with_a_deletion", t_same_with_a_deletion},
            {"with_a_deletion_nobody_can_make", t_same_with_a_deletion_nobody_can_make},
            {"after_a_second_withdrawal", t_same_after_a_second_withdrawal},
            {"with_a_new_text", t_same_with_a_new_text},
            {"with_a_second_new_text", t_same_with_a_second_new_text},
            {"with_another_destination", t_same_with_another_destination},
            {"without_a_destination", t_same_without_a_destination},
            {"on_a_channel_that_cannot_change", t_same_on_a_channel_that_cannot_change},
            {"on_a_channel_worked_by_hand", t_same_on_a_channel_worked_by_hand})

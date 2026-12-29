#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_sheets/tests/claims_words.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_claims_page.h"
#include "systems/posting/system/walks/tests/posting_walk_kept.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    CLAIMS_STEPS = 30,
    CLAIMS_PART = 6,
    CLAIMS_STORY = 32,
    CLAIMS_GRACE_S = 300,
    CLAIMS_FAR_S = 4 * 3600,
    CLAIMS_ROUNDS = 64,
    CLAIMS_EXCUSE_COUNT = 4,
    CLAIMS_LATE_S = 3600,
    CLAIMS_NO_SECRET = 6
};

static const char CLAIMS_LETTERS[CLAIMS_STEPS + 1] = "+-09qlfxycaewrpLkHmRTSuVIzDC1M";
static const char CLAIMS_NEEDS_A_KEY[] = "lxyu";

typedef struct claims_excuse {
    const char *fault;
    bool (*applies)(void);
    const char *reason;
} claims_excuse;

typedef struct claims_truth {
    int64_t sent_utc;
    uint32_t sent;
} claims_truth;

static uint8_t claims_key;
static uint32_t claims_changes;
static uint32_t claims_seen;
static uint32_t claims_waited_unsent;
static uint32_t claims_excused[CLAIMS_EXCUSE_COUNT];
static bool claims_by_person;
static claims_page claims_said;
static claims_truth claims_done;
static char claims_words[640];

static bool claims_key_changes(ctest_t *test, uint8_t action) {
    channels_key_changed event = {.at_utc = walk_clock(), .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .action = action, .person = 1u};
    if ((action == CHANNELS_KEY_SET) == (claims_key == POSTING_ALERTS_KEY_THERE)) return false;
    if (action == CHANNELS_KEY_REMOVED && claims_key != POSTING_ALERTS_KEY_THERE) return false;
    claims_changes += 1u;
    event.change = claims_changes;
    event.is_set = action == CHANNELS_KEY_SET ? 1u : 0u;
    event.fingerprint[0] = event.is_set != 0u ? 0x42u : 0u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
    claims_key = action == CHANNELS_KEY_SET ? POSTING_ALERTS_KEY_THERE : POSTING_ALERTS_KEY_MISSING;
    walk_read_log();
    return true;
}

static void claims_after_an_answer(void) {
    walk_now()->call.is_open = 0;
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
}

static bool claims_is_busy(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1500}}"};
    if (walk_now()->call.is_open == 0) return false;
    CHECK_EQ_I64(test, walk_answer_to(walk_now()->call.go_seq, &busy), EVSTEP_DONE);
    claims_after_an_answer();
    return true;
}

static bool claims_has_no_key(ctest_t *test) {
    const e2e_answer_spec missing = {.outcome = CLAIMS_NO_SECRET, .exchanged = 0u, .body = ""};
    if (walk_now()->call.is_open == 0) return false;
    CHECK_EQ_I64(test, walk_answer_to(walk_now()->call.go_seq, &missing), EVSTEP_DONE);
    claims_after_an_answer();
    return true;
}

static bool claims_switch(ctest_t *test, uint8_t is_on) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, is_on), EVSTEP_DONE);
    walk_read_log();
    return true;
}

static bool claims_person_acts(ctest_t *test) {
    const uint32_t before = walk_now()->message_count;
    const bool is_done = walk_take_first(test);
    claims_by_person = walk_now()->message_count > before && walk_now()->is_by_hand != 0;
    return is_done;
}

static bool claims_next_second(void) {
    walk_pass(1u);
    walk_pass(1u);
    return true;
}

static bool claims_step_without_a_key(ctest_t *test, char letter) {
    if (letter == 'f') return claims_has_no_key(test);
    return strchr(CLAIMS_NEEDS_A_KEY, letter) == NULL && walk_act(test, letter);
}

static bool claims_step(ctest_t *test, char letter) {
    switch (letter) {
    case '+': return claims_key_changes(test, CHANNELS_KEY_SET);
    case '-': return claims_key_changes(test, CHANNELS_KEY_REMOVED);
    case '0': return claims_switch(test, 0u);
    case '9': return claims_switch(test, 1u);
    case '1': return claims_person_acts(test);
    case 'T': return walk_act(test, letter) && claims_next_second();
    default: break;
    }
    if (claims_key == POSTING_ALERTS_KEY_MISSING) return claims_step_without_a_key(test, letter);
    return letter == 'q' ? claims_is_busy(test) : walk_act(test, letter);
}

static void claims_answer(ctest_t *test) {
    const uint8_t method = walk_now()->call.method;
    if (walk_now()->call.is_open == 0) return;
    if (claims_key == POSTING_ALERTS_KEY_MISSING) {
        (void)claims_has_no_key(test);
        return;
    }
    (void)walk_answer_call(test, WALK_OK);
    if (method != WALK_SEND && method != WALK_EDIT) return;
    if (claims_done.sent == 0u) claims_done.sent_utc = walk_clock();
    claims_done.sent += 1u;
}

static void claims_run_to(ctest_t *test, int64_t until) {
    claims_answer(test);
    for (uint32_t round = 0u; round < CLAIMS_ROUNDS && walk_clock() < until; round++) {
        const int64_t left = until - walk_clock();
        walk_pass(left > 900 ? 600u : (uint32_t)(left > 60 ? 60 : left));
        claims_answer(test);
    }
}

static bool claims_is_lost(void) {
    return walk_open_loss(NULL) != NULL;
}

static bool claims_person_lied(void) {
    return walk_now()->has_lied != 0;
}

static bool claims_person_posted(void) {
    return claims_by_person;
}

static const claims_excuse CLAIMS_EXCUSES[CLAIMS_EXCUSE_COUNT] = {
    {"online, but it is not", claims_person_lied, "a person told Claude the post is online and it is not (letter u): the page can only repeat it"},
    {"still online, but it is not", claims_person_lied, "the same false word, and the post was taken back after it: the page can only repeat it"},
    {"by hand, but it is online", claims_person_posted, "the person has posted it by hand a moment ago and has not told Claude yet (letter 1)"},
    {"says it is being sent, and it stays", claims_is_lost,
     "the server went down with the post in the air: no answer ever comes, and the page then says it is not known"}};

static void claims_fault(ctest_t *test, const char *story, const char *fault) {
    for (uint32_t index = 0u; index < CLAIMS_EXCUSE_COUNT; index++) {
        if (strcmp(CLAIMS_EXCUSES[index].fault, fault) != 0 || !CLAIMS_EXCUSES[index].applies()) continue;
        claims_excused[index] += CLAIMS_EXCUSES[index].reason[0] != '\0' ? 1u : 0u;
        return;
    }
    (void)snprintf(claims_words, sizeof claims_words, "%s: %s [%s|yes %s|%s|%s|%s|row %s] sent %u", story, fault, claims_said.state,
                   claims_said.approval, claims_said.label, claims_said.held, claims_said.warning, claims_said.row, (unsigned)claims_done.sent);
    CHECK_EQ_STR(test, claims_words, "");
    (void)fprintf(stderr, "CLAIM %s\n", claims_words);
}

static uint32_t claims_class(const char *state) {
    static const char *const apart[] = {"not_sure", "being_sent", "posted", "planned", "waits_for_the_others"};
    uint32_t index = 0u;
    while (index < sizeof apart / sizeof apart[0] && strcmp(apart[index], state) != 0) index += 1u;
    return index;
}
static bool claims_names_a_doubt(void) {
    return claims_said.is_not_sure || claims_words_in(CLAIMS_WORDS_DOUBT, claims_said.held);
}

static void claims_compare_state(ctest_t *test, const char *story) {
    const bool is_lost = claims_is_lost();
    if (claims_said.is_by_hand && is_lost) claims_fault(test, story, "by hand, but an answer is lost");
    if (claims_said.is_by_hand && walk_online() > 0u) claims_fault(test, story, "by hand, but it is online");
    if (is_lost && !claims_names_a_doubt()) claims_fault(test, story, "an answer is lost, and the page does not say so");
    if (claims_said.is_not_sure && !is_lost) claims_fault(test, story, "not known, but every answer came");
    if (claims_said.is_not_sure != claims_said.is_doubted) claims_fault(test, story, "the warning is not the state's");
}

static void claims_compare_message(ctest_t *test, const char *story, bool is_gone) {
    const bool is_there = walk_online() > 0u;
    const bool is_absent = !is_there && !claims_is_lost();
    if (claims_said.is_online && is_absent) claims_fault(test, story, "online, but it is not");
    if (is_gone && is_there) claims_fault(test, story, "not online, but it is");
    if (claims_said.says_still_online && is_absent) claims_fault(test, story, "still online, but it is not");
}

static void claims_compare_sense(ctest_t *test, const char *story) {
    const bool is_off = strcmp(claims_said.state, "switched_off") == 0;
    const bool is_planned = strcmp(claims_said.label, "Planned for") == 0;
    if (claims_said.rows > 1u) claims_fault(test, story, "the post stands twice in one list");
    if (is_off && walk_online() > 0u && !claims_said.says_still_online) claims_fault(test, story, "switched off, and the old text is not named");
    if (claims_said.is_not_sure && is_planned && claims_said.at_utc > 0 && claims_said.at_utc <= walk_clock()) {
        claims_fault(test, story, "planned for a time that has passed");
    }
}

static bool claims_state_is_one_of(const char *const *states, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (strcmp(states[index], claims_said.state) == 0) return true;
    }
    return false;
}

static void claims_compare_none(ctest_t *test, const char *story) {
    static const char *const out[] = {"being_sent", "posted"};
    if (strcmp(claims_said.state, "needs_a_new_yes") == 0) claims_fault(test, story, "nobody approved it, and the page asks for a new yes");
    if (!claims_said.approval_has_why && claims_state_is_one_of(out, sizeof out / sizeof out[0])) {
        claims_fault(test, story, "nobody approved it, and the page does not say why something of it is out");
    }
}

static void claims_compare_approval(ctest_t *test, const char *story) {
    static const char *const asks[] = {"needs_a_yes", "needs_a_new_yes", "text_is_old", "out_of_date"};
    static const char *const goes[] = {"planned", "waits_for_the_others", "no_time_yet"};
    const bool counts = strcmp(claims_said.approval, "counts") == 0;
    if (claims_said.approval[0] == '\0') claims_fault(test, story, "the page does not say whether somebody approved it");
    if (counts && claims_state_is_one_of(asks, sizeof asks / sizeof asks[0])) claims_fault(test, story, "the yes counts, and the page asks for one");
    if (!counts && claims_state_is_one_of(goes, sizeof goes / sizeof goes[0])) claims_fault(test, story, "no yes counts, and the page says it goes out");
    if (strcmp(claims_said.approval, "none") == 0) claims_compare_none(test, story);
}

static bool claims_is_in_the_air(void) {
    return walk_now()->call.is_open != 0 && walk_now()->call.method != WALK_DELETE;
}

static void claims_compare_reason(ctest_t *test, const char *story) {
    if (strcmp(claims_said.row, "not_sent") != 0 || claims_said.reason[0] != '\0') return;
    claims_fault(test, story, "a list says that it was not sent, and does not say why");
}

static void claims_compare_now(ctest_t *test, const char *story) {
    const bool is_gone = claims_said.is_not_online && !claims_said.says_still_online;
    claims_compare_state(test, story);
    claims_compare_reason(test, story);
    claims_compare_message(test, story, is_gone);
    claims_compare_sense(test, story);
    claims_compare_approval(test, story);
    if (claims_is_in_the_air() && claims_said.kind != CLAIMS_IS_BEING_SENT && !is_gone) {
        claims_fault(test, story, "in the air, and the page does not say so");
    }
    if (claims_said.row[0] == '\0') return;
    if (claims_class(claims_said.row) != claims_class(claims_said.state)) claims_fault(test, story, "the row and the page differ");
}

static void claims_compare_time(ctest_t *test, const char *story, int64_t now) {
    const int64_t due = claims_said.at_utc > now ? claims_said.at_utc : now;
    if (claims_said.kind == CLAIMS_GOES_OUT_AT_THE_LATEST) {
        claims_run_to(test, due + CLAIMS_LATE_S);
        if (claims_done.sent == 0u) claims_fault(test, story, "says at the latest, and it stays");
        return;
    }
    claims_run_to(test, due - 1);
    if (claims_done.sent != 0u && claims_said.at_utc > now) claims_fault(test, story, "goes out before its time");
    claims_run_to(test, due + CLAIMS_GRACE_S);
    if (claims_done.sent == 0u) claims_fault(test, story, "says it goes out, and it stays");
}

static void claims_compare_then(ctest_t *test, const char *story) {
    const int64_t now = walk_clock();
    if (claims_said.kind == CLAIMS_GOES_OUT || claims_said.kind == CLAIMS_GOES_OUT_AT_THE_LATEST) {
        claims_compare_time(test, story, now);
        return;
    }
    claims_run_to(test, now + CLAIMS_FAR_S);
    if (claims_said.kind == CLAIMS_NOTHING_BY_ITSELF && claims_done.sent != 0u) claims_fault(test, story, "goes out, and the page did not say so");
    if (claims_said.kind == CLAIMS_GOES_OUT_LATER && claims_done.sent == 0u) claims_fault(test, story, "says it goes out later, and it stays");
    if (claims_said.kind == CLAIMS_IS_BEING_SENT && claims_done.sent == 0u) claims_fault(test, story, "says it is being sent, and it stays");
}

static void claims_keep(const char *base, const char *steps, int count) {
    char story[CLAIMS_STORY];
    (void)snprintf(story, sizeof story, "%s %.*s", base, count, steps);
    walk_kept_add(story, walk_start_length(base));
}

static bool claims_start(ctest_t *test, const char *base) {
    walk_kept_also(&claims_key, sizeof claims_key);
    walk_kept_also(&claims_changes, sizeof claims_changes);
    walk_kept_also(&claims_by_person, sizeof claims_by_person);
    walk_kept_also(&claims_done, sizeof claims_done);
    claims_key = POSTING_ALERTS_KEY_UNKNOWN;
    claims_changes = 0u;
    claims_by_person = false;
    claims_done = (claims_truth){0};
    if (!walk_play(test, base)) return false;
    claims_keep(base, "", 0);
    return true;
}

static bool claims_steps(ctest_t *test, const char *base, const char *steps) {
    char story[CLAIMS_STORY];
    const size_t first = strlen(base) + 1u;
    size_t played = 0u;
    (void)snprintf(story, sizeof story, "%s %s", base, steps);
    if (!walk_kept_back(story, walk_start_length(base), &played) || played < first) {
        if (!claims_start(test, base)) return false;
        played = first;
    }
    for (; story[played] != '\0'; played++) {
        if (!claims_step(test, story[played])) return false;
        if (played == first) claims_keep(base, steps, 1);
    }
    return true;
}

static bool claims_play(ctest_t *test, const char *base, const char *steps) {
    char story[CLAIMS_STORY];
    if (!claims_steps(test, base, steps)) return false;
    (void)snprintf(story, sizeof story, "%s %s", base, steps);
    CHECK(test, claims_read(&claims_said));
    claims_seen += 1u;
    claims_waited_unsent += claims_said.waits_unsent ? 1u : 0u;
    claims_compare_now(test, story);
    claims_compare_then(test, story);
    CHECK(test, claims_read(&claims_said));
    claims_compare_now(test, strcat(story, " then"));
    return true;
}

static void claims_after(ctest_t *test, const char *base, uint32_t part) {
    char steps[3] = {0};
    claims_seen = 0u;
    claims_waited_unsent = 0u;
    if (part == 0u) CHECK(test, claims_play(test, base, ""));
    for (uint32_t first = part * CLAIMS_PART; first < (part + 1u) * CLAIMS_PART; first++) {
        steps[0] = CLAIMS_LETTERS[first];
        steps[1] = '\0';
        if (!claims_play(test, base, steps)) continue;
        for (uint32_t second = 0u; second < CLAIMS_STEPS; second++) {
            steps[1] = CLAIMS_LETTERS[second];
            (void)claims_play(test, base, steps);
        }
    }
    CHECK(test, claims_seen >= 1u || part != 0u);
}

static void t_claims_after_a_post_of_an_event_0(ctest_t *test) {
    claims_after(test, "", 0u);
    CHECK(test, claims_waited_unsent > 0u);
}

static void t_claims_after_a_post_of_an_event_1(ctest_t *test) { claims_after(test, "", 1u); }
static void t_claims_after_a_post_of_an_event_2(ctest_t *test) { claims_after(test, "", 2u); }
static void t_claims_after_a_post_of_an_event_3(ctest_t *test) { claims_after(test, "", 3u); }
static void t_claims_after_a_post_of_an_event_4(ctest_t *test) { claims_after(test, "", 4u); }
static void t_claims_after_a_post_without_event_0(ctest_t *test) {
    claims_after(test, "n", 0u);
    CHECK(test, claims_waited_unsent > 0u);
}

static void t_claims_after_a_post_without_event_1(ctest_t *test) { claims_after(test, "n", 1u); }
static void t_claims_after_a_post_without_event_2(ctest_t *test) { claims_after(test, "n", 2u); }
static void t_claims_after_a_post_without_event_3(ctest_t *test) { claims_after(test, "n", 3u); }
static void t_claims_after_a_post_without_event_4(ctest_t *test) { claims_after(test, "n", 4u); }
static void t_claims_after_a_post_by_hand_0(ctest_t *test) { claims_after(test, "h", 0u); }
static void t_claims_after_a_post_by_hand_1(ctest_t *test) { claims_after(test, "h", 1u); }
static void t_claims_after_a_post_by_hand_2(ctest_t *test) { claims_after(test, "h", 2u); }
static void t_claims_after_a_post_by_hand_3(ctest_t *test) { claims_after(test, "h", 3u); }
static void t_claims_after_a_post_by_hand_4(ctest_t *test) { claims_after(test, "h", 4u); }
static void t_claims_after_a_post_for_later_0(ctest_t *test) { claims_after(test, "Z", 0u); }
static void t_claims_after_a_post_for_later_1(ctest_t *test) { claims_after(test, "Z", 1u); }
static void t_claims_after_a_post_for_later_2(ctest_t *test) { claims_after(test, "Z", 2u); }
static void t_claims_after_a_post_for_later_3(ctest_t *test) { claims_after(test, "Z", 3u); }
static void t_claims_after_a_post_for_later_4(ctest_t *test) { claims_after(test, "Z", 4u); }
static void t_claims_after_a_lost_answer_0(ctest_t *test) { claims_after(test, "x", 0u); }
static void t_claims_after_a_lost_answer_1(ctest_t *test) { claims_after(test, "x", 1u); }
static void t_claims_after_a_lost_answer_2(ctest_t *test) { claims_after(test, "x", 2u); }
static void t_claims_after_a_lost_answer_3(ctest_t *test) { claims_after(test, "x", 3u); }
static void t_claims_after_a_lost_answer_4(ctest_t *test) { claims_after(test, "x", 4u); }
static void t_claims_after_a_refusal_0(ctest_t *test) { claims_after(test, "f", 0u); }
static void t_claims_after_a_refusal_1(ctest_t *test) { claims_after(test, "f", 1u); }
static void t_claims_after_a_refusal_2(ctest_t *test) { claims_after(test, "f", 2u); }
static void t_claims_after_a_refusal_3(ctest_t *test) { claims_after(test, "f", 3u); }
static void t_claims_after_a_refusal_4(ctest_t *test) { claims_after(test, "f", 4u); }
static void t_claims_after_a_new_text_0(ctest_t *test) { claims_after(test, "le", 0u); }
static void t_claims_after_a_new_text_1(ctest_t *test) { claims_after(test, "le", 1u); }
static void t_claims_after_a_new_text_2(ctest_t *test) { claims_after(test, "le", 2u); }
static void t_claims_after_a_new_text_3(ctest_t *test) { claims_after(test, "le", 3u); }
static void t_claims_after_a_new_text_4(ctest_t *test) { claims_after(test, "le", 4u); }
static void t_claims_after_a_correction_0(ctest_t *test) { claims_after(test, "lea", 0u); }
static void t_claims_after_a_correction_1(ctest_t *test) { claims_after(test, "lea", 1u); }
static void t_claims_after_a_correction_2(ctest_t *test) { claims_after(test, "lea", 2u); }
static void t_claims_after_a_correction_3(ctest_t *test) { claims_after(test, "lea", 3u); }
static void t_claims_after_a_correction_4(ctest_t *test) { claims_after(test, "lea", 4u); }
static void t_claims_after_a_deletion_0(ctest_t *test) { claims_after(test, "lw", 0u); }
static void t_claims_after_a_deletion_1(ctest_t *test) { claims_after(test, "lw", 1u); }
static void t_claims_after_a_deletion_2(ctest_t *test) { claims_after(test, "lw", 2u); }
static void t_claims_after_a_deletion_3(ctest_t *test) { claims_after(test, "lw", 3u); }
static void t_claims_after_a_deletion_4(ctest_t *test) { claims_after(test, "lw", 4u); }
static void t_claims_after_a_week_0(ctest_t *test) { claims_after(test, "W", 0u); }
static void t_claims_after_a_week_1(ctest_t *test) { claims_after(test, "W", 1u); }
static void t_claims_after_a_week_2(ctest_t *test) { claims_after(test, "W", 2u); }
static void t_claims_after_a_week_3(ctest_t *test) { claims_after(test, "W", 3u); }
static void t_claims_after_a_week_4(ctest_t *test) { claims_after(test, "W", 4u); }

CTEST_SUITE("posting_claims",
            {"after_a_post_of_an_event_0", t_claims_after_a_post_of_an_event_0}, {"after_a_post_of_an_event_1", t_claims_after_a_post_of_an_event_1},
            {"after_a_post_of_an_event_2", t_claims_after_a_post_of_an_event_2}, {"after_a_post_of_an_event_3", t_claims_after_a_post_of_an_event_3},
            {"after_a_post_of_an_event_4", t_claims_after_a_post_of_an_event_4}, {"after_a_post_without_event_0", t_claims_after_a_post_without_event_0},
            {"after_a_post_without_event_1", t_claims_after_a_post_without_event_1}, {"after_a_post_without_event_2", t_claims_after_a_post_without_event_2},
            {"after_a_post_without_event_3", t_claims_after_a_post_without_event_3}, {"after_a_post_without_event_4", t_claims_after_a_post_without_event_4},
            {"after_a_post_by_hand_0", t_claims_after_a_post_by_hand_0}, {"after_a_post_by_hand_1", t_claims_after_a_post_by_hand_1},
            {"after_a_post_by_hand_2", t_claims_after_a_post_by_hand_2}, {"after_a_post_by_hand_3", t_claims_after_a_post_by_hand_3},
            {"after_a_post_by_hand_4", t_claims_after_a_post_by_hand_4}, {"after_a_post_for_later_0", t_claims_after_a_post_for_later_0},
            {"after_a_post_for_later_1", t_claims_after_a_post_for_later_1}, {"after_a_post_for_later_2", t_claims_after_a_post_for_later_2},
            {"after_a_post_for_later_3", t_claims_after_a_post_for_later_3}, {"after_a_post_for_later_4", t_claims_after_a_post_for_later_4},
            {"after_a_lost_answer_0", t_claims_after_a_lost_answer_0}, {"after_a_lost_answer_1", t_claims_after_a_lost_answer_1},
            {"after_a_lost_answer_2", t_claims_after_a_lost_answer_2}, {"after_a_lost_answer_3", t_claims_after_a_lost_answer_3},
            {"after_a_lost_answer_4", t_claims_after_a_lost_answer_4}, {"after_a_refusal_0", t_claims_after_a_refusal_0},
            {"after_a_refusal_1", t_claims_after_a_refusal_1}, {"after_a_refusal_2", t_claims_after_a_refusal_2},
            {"after_a_refusal_3", t_claims_after_a_refusal_3}, {"after_a_refusal_4", t_claims_after_a_refusal_4},
            {"after_a_new_text_0", t_claims_after_a_new_text_0}, {"after_a_new_text_1", t_claims_after_a_new_text_1},
            {"after_a_new_text_2", t_claims_after_a_new_text_2}, {"after_a_new_text_3", t_claims_after_a_new_text_3},
            {"after_a_new_text_4", t_claims_after_a_new_text_4}, {"after_a_correction_0", t_claims_after_a_correction_0},
            {"after_a_correction_1", t_claims_after_a_correction_1}, {"after_a_correction_2", t_claims_after_a_correction_2},
            {"after_a_correction_3", t_claims_after_a_correction_3}, {"after_a_correction_4", t_claims_after_a_correction_4},
            {"after_a_deletion_0", t_claims_after_a_deletion_0}, {"after_a_deletion_1", t_claims_after_a_deletion_1},
            {"after_a_deletion_2", t_claims_after_a_deletion_2}, {"after_a_deletion_3", t_claims_after_a_deletion_3},
            {"after_a_deletion_4", t_claims_after_a_deletion_4}, {"after_a_week_0", t_claims_after_a_week_0},
            {"after_a_week_1", t_claims_after_a_week_1}, {"after_a_week_2", t_claims_after_a_week_2},
            {"after_a_week_3", t_claims_after_a_week_3}, {"after_a_week_4", t_claims_after_a_week_4})

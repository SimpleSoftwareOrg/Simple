#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { ADVICE_WAYS = 24, ADVICE_WAY = 320, ADVICE_ARGS = 512, ADVICE_ANSWER = 8192, ADVICE_TICKS_S = 5, ADVICE_TURNS = 4 };

typedef enum advice_step {
    ADVICE_WITHDRAW,
    ADVICE_EDIT,
    ADVICE_APPROVE,
    ADVICE_SCHEDULE,
    ADVICE_RENAME,
    ADVICE_ALLOW_WORD,
    ADVICE_ALLOW_PRICES,
    ADVICE_PUBLISH,
    ADVICE_STEPS
} advice_step;

typedef struct advice_known {
    const char *answer;
    advice_step step;
    uint8_t reserved[4];
} advice_known;

typedef struct advice_story {
    char story[WALK_STORY];
    char ways[ADVICE_WAYS][ADVICE_WAY];
    uint32_t count;
    uint32_t wait_s;
    uint8_t keeps_text;
    uint8_t reserved[7];
} advice_story;

static const char *const ADVICE_WORDS[ADVICE_STEPS] = {
    "withdraw", "edit", "approve", "schedule", "change the event name", "with kind term_remove", "with kind cadence", "Publish it"};

static const advice_known ADVICE_KNOWN[] = {
    {.step = ADVICE_EDIT, .answer = "Remove it there by hand, call withdraw and do what its answer says, then edit, approve and schedule"},
    {.step = ADVICE_SCHEDULE, .answer = "has another destination since then, so Simple cannot change the old post. What to do:"},
    {.step = ADVICE_APPROVE, .answer = "Not approved: the event is over."},
    {.step = ADVICE_SCHEDULE, .answer = "No other time before the start works."}};

static advice_story advice_now;
static char advice_answer[ADVICE_ANSWER];
static char advice_args[ADVICE_ARGS];
static uint32_t advice_followed;

static const posts_entry *advice_post(void) {
    char hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    walk_name_post(hex);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        unsigned int value = 0;
        (void)sscanf(hex + index * 2u, "%2x", &value);
        post_id[index] = (uint8_t)value;
    }
    return posts_find(posting_bench_posts(approval_kit_bench()), post_id);
}

static bool advice_open(ctest_t *test) {
    if (!walk_play(test, advice_now.story)) return false;
    if (advice_now.wait_s > 0) walk_pass(advice_now.wait_s);
    advice_now.keeps_text = 0;
    return true;
}

static bool advice_has_way(const char *way) {
    for (uint32_t index = 0; index < advice_now.count; index++) {
        if (strstr(advice_now.ways[index], way) != NULL) return true;
    }
    return false;
}

static void advice_keep_way(ctest_t *test, const char *start, size_t length) {
    char way[ADVICE_WAY];
    CHECK(test, length < sizeof way);
    if (length >= sizeof way) return;
    memcpy(way, start, length);
    way[length] = '\0';
    if (advice_has_way(way)) return;
    CHECK(test, advice_now.count < ADVICE_WAYS);
    if (advice_now.count >= ADVICE_WAYS) return;
    memcpy(advice_now.ways[advice_now.count], way, length + 1u);
    advice_now.count += 1u;
}

static void advice_keep_all_ways(ctest_t *test, const char *advice) {
    const char *start = advice;
    while (start != NULL) {
        const char *rest = strncmp(start, "Publish it there first. ", 24u) == 0 ? start + 24 : start;
        const size_t length = (size_t)(rest - start) + strcspn(rest, ";.\n");
        const char *comma_or = strstr(rest, ", or ");
        const bool has_comma = comma_or != NULL && (size_t)(comma_or - start) < length;
        const size_t cut = has_comma ? (size_t)(comma_or - start) : length;
        const bool has_other = has_comma || strncmp(start + length, "; or ", 5u) == 0;
        advice_keep_way(test, start, cut);
        start = has_other ? start + cut + 5u : NULL;
    }
}

static void advice_read_sentences(ctest_t *test) {
    static const char *const LEADS[] = {"Publish it there first. To post it after all, ", "To post it after all, ", "To send it as a new post, ",
                                         "To use it after all, ", "To use it again, "};
    (void)snprintf(advice_answer, sizeof advice_answer, "%s", approval_kit_reply());
    for (size_t index = 0; index < sizeof LEADS / sizeof LEADS[0]; index++) {
        for (const char *found = strstr(advice_answer, LEADS[index]); found != NULL; found = strstr(found + 1, LEADS[index])) {
            advice_keep_all_ways(test, index == 0u ? found : found + strlen(LEADS[index]));
        }
    }
}

static void advice_read_rows(ctest_t *test, uint16_t tool) {
    char hex[WALK_HEX];
    walk_name_post(hex);
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    (void)snprintf(advice_answer, sizeof advice_answer, "%s", approval_kit_reply());
    for (char *row = strtok(advice_answer, "\n"); row != NULL; row = strtok(NULL, "\n")) {
        const char *todo = strstr(row, " do=");
        if (todo != NULL && strstr(row, hex) != NULL) advice_keep_all_ways(test, todo + 4);
    }
}

static void advice_gather(ctest_t *test) {
    advice_now.count = 0;
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    advice_read_sentences(test);
    advice_read_rows(test, POSTING_TOOL_WAITING);
    advice_read_rows(test, POSTING_TOOL_ALERTS);
    if (!walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"")) advice_read_sentences(test);
    if (!advice_open(test)) return;
    if (!walk_post_tool(test, POSTING_TOOL_WITHDRAW, "")) advice_read_sentences(test);
}

static void advice_rule_is_off(ctest_t *test, bool is_word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    const char *word = walk_now()->draft_text == 0u ? "dance" : "number";
    const size_t length = strlen(word);
    const editorial_rule_term term = {.term_bytes = (uint8_t)length};
    const editorial_rule_cadence_set cadence = {.channel = walk_now()->channel, .max_per_day = 2u};
    memcpy(room, &term, sizeof term);
    memcpy(room + sizeof term, word, length);
    if (is_word) {
        CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_REMOVED, room, (uint32_t)(sizeof term + length)), EVSTEP_DONE);
    } else {
        CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &cadence, sizeof cadence), EVSTEP_DONE);
    }
    advice_now.keeps_text = 1u;
}

static void advice_same_text(core_str_t old) {
    size_t used = (size_t)snprintf(advice_args, sizeof advice_args, ",\"text\":\"");
    for (size_t index = 0; index < old.len && used + 4u < sizeof advice_args; index++) {
        const bool is_line = old.ptr[index] == '\n';
        if (is_line || old.ptr[index] == '"') advice_args[used++] = '\\';
        advice_args[used++] = is_line ? 'n' : old.ptr[index];
    }
    memcpy(advice_args + used, "\"", 2u);
}

static bool advice_edit(ctest_t *test) {
    const posts_entry *entry = advice_post();
    const core_str_t old = entry == NULL ? (core_str_t){NULL, 0} : posts_text_of(posting_bench_posts(approval_kit_bench()), entry->post_id);
    const bool needs_short = walk_now()->text_max != 0u && walk_now()->text_max < 21u;
    if (needs_short) (void)snprintf(advice_args, sizeof advice_args, ",\"text\":\"Ok\"");
    else if (advice_now.keeps_text != 0 && old.ptr != NULL) advice_same_text(old);
    else (void)snprintf(advice_args, sizeof advice_args, ",\"text\":\"Quiet music all night\"");
    return walk_post_tool(test, POSTING_TOOL_EDIT, advice_args);
}

static bool advice_approve_shown(ctest_t *test) {
    const char *hash;
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    hash = strstr(approval_kit_reply(), "content_hash: ");
    if (hash == NULL) return false;
    (void)snprintf(advice_args, sizeof advice_args, ",\"content_hash\":\"%.64s\"", hash + strlen("content_hash: "));
    return walk_post_tool(test, POSTING_TOOL_APPROVE, advice_args);
}

static bool advice_approve(ctest_t *test) {
    if (advice_approve_shown(test)) return true;
    if (!approval_kit_says("Publish it there first. To post it after all, call edit, then approve")) return false;
    return walk_act(test, 'P') && advice_edit(test) && advice_approve_shown(test);
}

static bool advice_withdraw(ctest_t *test) {
    const bool is_taken = walk_act(test, 'w');
    if (is_taken && walk_online() > 0) walk_settle(test);
    return is_taken;
}

static bool advice_schedule(ctest_t *test) {
    for (uint32_t turn = 0; turn < ADVICE_TURNS; turn++) {
        const char *suggested;
        if (walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"")) return true;
        suggested = strstr(approval_kit_reply(), "call schedule with at \"");
        if (suggested != NULL) {
            (void)snprintf(advice_args, sizeof advice_args, ",\"at\":\"%.16s\"", suggested + strlen("call schedule with at \""));
            return walk_post_tool(test, POSTING_TOOL_SCHEDULE, advice_args);
        }
        if (!approval_kit_says("wait until it is deleted")) return false;
        walk_settle(test);
        if (walk_online() > 0) (void)walk_take_first(test);
    }
    return false;
}

static bool advice_is_known(advice_step step) {
    for (size_t index = 0; index < sizeof ADVICE_KNOWN / sizeof ADVICE_KNOWN[0]; index++) {
        if (ADVICE_KNOWN[index].step == step && approval_kit_says(ADVICE_KNOWN[index].answer)) return true;
    }
    return false;
}

static bool advice_take(ctest_t *test, advice_step step) {
    switch (step) {
    case ADVICE_WITHDRAW: return advice_withdraw(test);
    case ADVICE_EDIT: return advice_edit(test);
    case ADVICE_APPROVE: return advice_approve(test);
    case ADVICE_SCHEDULE: return advice_schedule(test);
    case ADVICE_PUBLISH: return walk_act(test, 'P');
    case ADVICE_RENAME: approval_kit_name(test, "Quiet night"); return true;
    default: advice_rule_is_off(test, step == ADVICE_ALLOW_WORD); return true;
    }
}

static advice_step advice_step_at(const char *way, const char *here) {
    if (here > way && (isalnum((unsigned char)here[-1]) != 0 || here[-1] == '_')) return ADVICE_STEPS;
    for (uint32_t step = 0; step < ADVICE_STEPS; step++) {
        const size_t length = strlen(ADVICE_WORDS[step]);
        if (strncmp(here, ADVICE_WORDS[step], length) != 0) continue;
        if (isalnum((unsigned char)here[length]) == 0 && here[length] != '_') return (advice_step)step;
    }
    return ADVICE_STEPS;
}

static bool advice_waits_for_more(const char *way) {
    static const char *const OTHERS[] = {"resolve", "compose", "route_ids_set", "wait", "nothing", "open the channel", "by hand", "look whether"};
    for (size_t index = 0; index < sizeof OTHERS / sizeof OTHERS[0]; index++) {
        if (strstr(way, OTHERS[index]) != NULL) return true;
    }
    return false;
}

static void advice_follow(ctest_t *test, const char *way) {
    if (advice_waits_for_more(way) || !advice_open(test)) return;
    for (const char *here = way; *here != '\0'; here++) {
        const advice_step step = advice_step_at(way, here);
        if (step == ADVICE_STEPS) continue;
        if (!advice_take(test, step)) {
            if (advice_is_known(step)) return;
            (void)fprintf(stderr, "history %s (%u s) is told \"%s\", and %s answers: %.400s\n", advice_now.story, (unsigned)advice_now.wait_s, way,
                          ADVICE_WORDS[step], approval_kit_reply());
            CHECK(test, false);
            return;
        }
        advice_followed += 1u;
    }
}

static void advice_check(ctest_t *test, const char *story) {
    for (uint32_t turn = 0; turn < 2u; turn++) {
        (void)snprintf(advice_now.story, sizeof advice_now.story, "%s", story);
        advice_now.wait_s = turn * ADVICE_TICKS_S;
        if (!advice_open(test)) return;
        advice_gather(test);
        for (uint32_t index = 0; index < advice_now.count; index++) advice_follow(test, advice_now.ways[index]);
    }
}

static void advice_check_pairs(ctest_t *test, const char *start, const char *firsts) {
    static const char SECONDS[] = "qmRHPVdUFwerSs~<";
    char story[WALK_STORY];
    advice_followed = 0;
    for (const char *one = firsts; *one != '\0'; one++) {
        (void)snprintf(story, sizeof story, "%s%c", start, *one);
        advice_check(test, story);
        for (const char *two = SECONDS; *two != '\0'; two++) {
            (void)snprintf(story, sizeof story, "%s%c%c", start, *one, *two);
            advice_check(test, story);
        }
    }
    CHECK(test, advice_followed > 0);
}

static void t_the_histories_a_reader_found(ctest_t *test) {
    static const char *const STORIES[] = {"hd", "hV", "Zd", "ZV", "hdU", "hCqm", "hSOR", "hHPd", "Zq", "hq", "Wq", "ZJaF", "hJaF"};
    advice_followed = 0;
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) advice_check(test, STORIES[index]);
    CHECK(test, advice_followed > 20u);
}

static void t_planned_rules(ctest_t *test) { advice_check_pairs(test, "h", "qJF"); }
static void t_planned_event(ctest_t *test) { advice_check_pairs(test, "h", "mRH"); }
static void t_planned_ends(ctest_t *test) { advice_check_pairs(test, "h", "EkzP"); }
static void t_planned_place(ctest_t *test) { advice_check_pairs(test, "h", "VdC"); }
static void t_planned_person(ctest_t *test) { advice_check_pairs(test, "h", "werS"); }
static void t_no_event_rules(ctest_t *test) { advice_check_pairs(test, "Z", "qJF"); }
static void t_no_event_place(ctest_t *test) { advice_check_pairs(test, "Z", "Vdwe"); }
static void t_online_rules(ctest_t *test) { advice_check_pairs(test, "le", "aqF"); }
static void t_online_event(ctest_t *test) { advice_check_pairs(test, "l", "mR"); }
static void t_online_event_late(ctest_t *test) { advice_check_pairs(test, "l", "He"); }
static void t_online_place(ctest_t *test) { advice_check_pairs(test, "l", "VdCw"); }
static void t_weekly_plain(ctest_t *test) { advice_check_pairs(test, "Q", "s~<qVd"); }
static void t_weekly_neighbour(ctest_t *test) { advice_check_pairs(test, "QN", "s~<qVd"); }
static void t_weekly_batch(ctest_t *test) { advice_check_pairs(test, "QB", "s~<qVd"); }

CTEST_SUITE("posting_advice_followed",
            {"the_histories_a_reader_found", t_the_histories_a_reader_found},
            {"planned_rules", t_planned_rules},
            {"planned_event", t_planned_event},
            {"planned_ends", t_planned_ends},
            {"planned_place", t_planned_place},
            {"planned_person", t_planned_person},
            {"no_event_rules", t_no_event_rules},
            {"no_event_place", t_no_event_place},
            {"online_rules", t_online_rules},
            {"online_event", t_online_event},
            {"online_event_late", t_online_event_late},
            {"online_place", t_online_place},
            {"weekly_plain", t_weekly_plain},
            {"weekly_neighbour", t_weekly_neighbour},
            {"weekly_batch", t_weekly_batch})

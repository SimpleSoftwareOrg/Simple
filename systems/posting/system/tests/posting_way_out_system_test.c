#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { WAY_BOT = 1, WAY_STORY = 32, WAY_NAME = 24, WAY_STEPS = 12, WAY_SUBJECT = 32, WAY_ROW = 1024,
       WAY_MOVED = APPROVAL_KIT_START + 3600, WAY_MOVED_AGAIN = APPROVAL_KIT_START + 7200, WAY_CANCELLED = 3,
       WAY_STARTS = 5, WAY_IN_AIR = 3, WAY_TAILS = 9, WAY_REFUSALS = 6 };

typedef struct way_step {
    char name[WAY_NAME];
    char pub_id[WAY_SUBJECT + 1];
    char by_hand;
} way_step;

static const char *const WAY_SENDING[WAY_STARTS] = {"s", "sc", "scl", "scx", "scf"};
static const char *const WAY_WITHDRAWN[WAY_STARTS] = {"sclw", "sclwc", "sclwcd", "sclwcx", "sclwcf"};
static const char *const WAY_MOVED_ONCE[WAY_STARTS] = {"sclma", "sclmac", "sclmacl", "sclmacx", "sclmacf"};
static const char *const WAY_WAITING[WAY_IN_AIR] = {"sc", "sclwc", "sclmac"};
static const char WAY_RIGHT_ANSWER[] = "ldl";
static const char *const WAY_CHANGES[WAY_TAILS] = {"", "w", "e", "er", "ea", "eap", "eam", "k", "m"};
static const char *const WAY_AFTER_A_NEW_TEXT[] = {"sclwceapxcl", "sclwceapxclm", "sclwceapxclw", "sclwceapxcx", "sclwcerxw"};

static const char *const WAY_REFUSED_ONCE[WAY_REFUSALS] = {"sclwcfw", "sclwcfew", "sclwcferw", "sclwcfeaw", "sclwcfeapw", "sclwcfeapclw"};

static way_step way_steps[WAY_STEPS];
static uint32_t way_step_count;
static uint16_t way_flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;

static void way_lose_the_answer(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static bool way_channel_does(ctest_t *test, char what) {
    static const char online[] =
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    static const char refused[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: refused\"}";
    if (what == 'c') approval_kit_run_to_call(test);
    else if (what == 'l') approval_kit_answer(test, online);
    else if (what == 'd') approval_kit_answer(test, "{\"ok\":true,\"result\":true}");
    else if (what == 'f') approval_kit_answer(test, refused);
    else if (what == 'x') way_lose_the_answer(test);
    else return false;
    return true;
}

static void way_move(ctest_t *test, int64_t start_utc) {
    approval_kit_event(test, start_utc, 1);
    approval_kit_run_to_call(test);
}

static void way_correct_by_hand(ctest_t *test) {
    static char args[128];
    const char *found;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    found = strstr(approval_kit_reply(), "action=resolve pub_id=");
    if (found == NULL) return;
    if (approval_kit_says("resolve with outcome not_online")) {
        CHECK(test, approval_kit_deleted_by_hand(test));
        return;
    }
    found += strlen("action=resolve pub_id=");
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.*s\",\"outcome\":\"online\"}", (int)WAY_SUBJECT, found);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void way_person_does(ctest_t *test, char what) {
    if (what == 'w') (void)approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
    else if (what == 'e') (void)approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"");
    else if (what == 'r') (void)approval_kit_post_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\"");
    else if (what == 'a') (void)approval_kit_approve(test);
    else if (what == 'p') (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    else if (what == 'm') way_move(test, WAY_MOVED);
    else if (what == 'n') way_move(test, WAY_MOVED_AGAIN);
    else if (what == 'h') way_correct_by_hand(test);
    else if (what == 'k') approval_kit_event(test, APPROVAL_KIT_START, WAY_CANCELLED);
}

static void way_is_online_without_a_number(ctest_t *test) {
    char args[96];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, WAY_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"online\"}", hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void way_reach(ctest_t *test, const char *story) {
    approval_kit_open(test, WAY_BOT, way_flags);
    approval_kit_schedule(test, WAY_BOT, POSTING_BENCH_START_UTC + 50);
    for (const char *step = story + 1; *step != '\0'; step++) {
        if (*step == 'u') {
            way_is_online_without_a_number(test);
            continue;
        }
        if (!way_channel_does(test, *step)) way_person_does(test, *step);
    }
}

static void way_copy_word(const char *from, char *word, size_t room) {
    size_t length = strspn(from, "abcdefghijklmnopqrstuvwxyz_0123456789");
    if (length >= room) length = room - 1u;
    memcpy(word, from, length);
    word[length] = '\0';
}

static void way_note(const char *name, const char *row) {
    way_step step = {.name = ""};
    const char *pub_id = strstr(row, "action=resolve pub_id=");
    way_copy_word(name, step.name, sizeof step.name);
    if (strcmp(step.name, "resolve") == 0 && pub_id != NULL) way_copy_word(pub_id + strlen("action=resolve pub_id="), step.pub_id, sizeof step.pub_id);
    else if (strcmp(step.name, "resolve") == 0 && strncmp(row, "pub ", 4) == 0) way_copy_word(row + 4, step.pub_id, sizeof step.pub_id);
    step.by_hand = strstr(row, "by hand, then call resolve with outcome \"online\"") != NULL ? 1 : 0;
    for (uint32_t index = 0; index < way_step_count; index++) {
        if (memcmp(&way_steps[index], &step, sizeof step) == 0) return;
    }
    if (way_step_count < WAY_STEPS) way_steps[way_step_count++] = step;
}

static void way_note_row(const char *line, size_t length) {
    static char row[WAY_ROW];
    const char *action;
    const char *call;
    if (length >= sizeof row) length = sizeof row - 1u;
    memcpy(row, line, length);
    row[length] = '\0';
    action = strstr(row, " action=");
    call = strstr(row, "call ");
    if (action == NULL) return;
    way_note(action + 8, row);
    if (strncmp(action + 8, "resolve", 7) == 0 && strstr(row, "or call withdraw") != NULL) way_note("withdraw", row);
    if (strncmp(action + 8, "show", 4) == 0 && call != NULL && strstr(row, "do not call") == NULL) way_note(call + 5, row);
}

static void way_read_the_lists(ctest_t *test) {
    static const uint16_t LISTS[] = {POSTING_TOOL_ALERTS, POSTING_TOOL_WAITING};
    way_step_count = 0;
    memset(way_steps, 0, sizeof way_steps);
    for (size_t list = 0; list < 2u; list++) {
        const char *line;
        CHECK(test, approval_kit_tool(test, LISTS[list], "{}"));
        for (line = approval_kit_reply(); *line != '\0'; line += strcspn(line, "\n") + (strchr(line, '\n') != NULL ? 1u : 0u)) {
            way_note_row(line, strcspn(line, "\n"));
        }
    }
}

static bool way_take(ctest_t *test, const way_step *step) {
    static char args[128];
    if (strcmp(step->name, "approve") == 0) return approval_kit_approve(test);
    if (strcmp(step->name, "withdraw") == 0) return approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
    if (strcmp(step->name, "edit") == 0) return approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Third text\"");
    if (strcmp(step->name, "schedule") == 0) return approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    if (strcmp(step->name, "show") == 0) return approval_kit_post_tool(test, POSTING_TOOL_SHOW, "");
    if (strcmp(step->name, "resolve") != 0) return strcmp(step->name, "none") == 0;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", step->pub_id, step->by_hand != 0 ? "online" : "not_online");
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool way_works(ctest_t *test, const char *story, const way_step *step) {
    way_reach(test, story);
    return way_take(test, step);
}

static bool way_any_change(ctest_t *test, const char *story) {
    static const way_step CHANGES[] = {{.name = "withdraw"}, {.name = "edit"}, {.name = "approve"}, {.name = "schedule"}};
    for (size_t index = 0; index < sizeof CHANGES / sizeof CHANGES[0]; index++) {
        if (way_works(test, story, &CHANGES[index])) return true;
    }
    return false;
}

static bool way_named_works(ctest_t *test, const char *story, const way_step *step) {
    bool works = way_works(test, story, step);
    if (!works) (void)fprintf(stderr, "story %s names %s: %.300s\n", story, step->name, approval_kit_reply());
    CHECK(test, works);
    return works && strcmp(step->name, "show") != 0 && strcmp(step->name, "none") != 0;
}

static void way_judge(ctest_t *test, const char *story) {
    static way_step named[WAY_STEPS];
    uint32_t count;
    bool is_open = false;
    way_reach(test, story);
    way_read_the_lists(test);
    count = way_step_count;
    memcpy(named, way_steps, sizeof named);
    CHECK(test, count < WAY_STEPS);
    for (uint32_t index = 0; index < count; index++) {
        is_open = way_named_works(test, story, &named[index]) || is_open;
    }
    if (is_open || way_any_change(test, story)) return;
    (void)fprintf(stderr, "story %s has no way out: %.300s\n", story, approval_kit_reply());
    CHECK(test, is_open);
}

static void way_judge_changes(ctest_t *test, const char *const beginnings[WAY_STARTS]) {
    char story[WAY_STORY];
    for (size_t start = 0; start < WAY_STARTS; start++) {
        for (size_t tail = 0; tail < WAY_TAILS; tail++) {
            (void)snprintf(story, sizeof story, "%s%s", beginnings[start], WAY_CHANGES[tail]);
            way_judge(test, story);
        }
    }
}

static void t_way_out_of_every_state_of_a_sending_and_every_named_step_works(ctest_t *test) {
    way_judge_changes(test, WAY_SENDING);
}

static void t_way_out_of_every_state_of_a_withdrawal_and_every_named_step_works(ctest_t *test) {
    way_judge_changes(test, WAY_WITHDRAWN);
}

static void t_way_out_of_every_state_of_a_correction_and_every_named_step_works(ctest_t *test) {
    way_judge_changes(test, WAY_MOVED_ONCE);
}

static void way_answer_late(ctest_t *test, size_t start, char answer) {
    char story[WAY_STORY];
    for (size_t tail = 1; tail < WAY_TAILS; tail++) {
        (void)snprintf(story, sizeof story, "%s%s%c", WAY_WAITING[start], WAY_CHANGES[tail], answer);
        way_judge(test, story);
    }
}

static void t_way_out_when_the_answer_comes_after_the_change(ctest_t *test) {
    for (size_t start = 0; start < WAY_IN_AIR; start++) {
        way_answer_late(test, start, WAY_RIGHT_ANSWER[start]);
        way_answer_late(test, start, 'x');
        way_answer_late(test, start, 'f');
    }
}

static void t_way_out_when_a_new_text_follows_a_lost_deletion(ctest_t *test) {
    for (size_t index = 0; index < sizeof WAY_AFTER_A_NEW_TEXT / sizeof WAY_AFTER_A_NEW_TEXT[0]; index++) {
        way_judge(test, WAY_AFTER_A_NEW_TEXT[index]);
    }
}

static void t_way_out_when_the_number_of_a_live_post_is_not_known(ctest_t *test) {
    static const char *const STARTS[] = {"scxu", "scxum", "scxuw", "scxuwe", "scxmu"};
    char story[WAY_STORY];
    for (size_t start = 0; start < sizeof STARTS / sizeof STARTS[0]; start++) {
        for (size_t tail = 0; tail < WAY_TAILS; tail++) {
            (void)snprintf(story, sizeof story, "%s%s", STARTS[start], WAY_CHANGES[tail]);
            way_judge(test, story);
        }
    }
}

static void t_way_out_when_a_refused_deletion_is_repeated(ctest_t *test) {
    static const char *const ANSWERS[] = {"", "c", "cd", "cf", "cx", "cfw", "cxw", "cfe", "cfew"};
    char story[WAY_STORY];
    for (size_t start = 0; start < WAY_REFUSALS; start++) {
        for (size_t answer = 0; answer < sizeof ANSWERS / sizeof ANSWERS[0]; answer++) {
            (void)snprintf(story, sizeof story, "%s%s", WAY_REFUSED_ONCE[start], ANSWERS[answer]);
            way_judge(test, story);
        }
    }
}

static void t_way_out_when_a_refused_change_is_corrected_by_hand(ctest_t *test) {
    static const char *const AFTER[] = {"",      "h",     "hn",   "hna",  "hnacl", "hnacf", "hnacfh", "hnacx", "hw", "hwcd", "hwcf",
                                        "hk",    "n",     "nh",   "na",   "nacl",  "nacf",  "nacfh",  "k",     "kh", "w",    "wh",   "wcfh"};
    char story[WAY_STORY];
    way_reach(test, "sclmacf");
    way_read_the_lists(test);
    CHECK(test, way_step_count >= 2u && way_steps[0].by_hand != 0 && strcmp(way_steps[1].name, "withdraw") == 0);
    for (size_t index = 0; index < sizeof AFTER / sizeof AFTER[0]; index++) {
        (void)snprintf(story, sizeof story, "sclmacf%s", AFTER[index]);
        way_judge(test, story);
    }
}

static void t_way_out_of_a_rejected_text_whatever_the_channel_can(ctest_t *test) {
    static const uint16_t FLAGS[] = {0, EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_CHAN_CAN_EDIT};
    static const char *const STORIES[] = {"scxumer", "scxuer", "scxmuer", "scler", "sclmer", "sclerk", "sclerm"};
    const uint16_t both = way_flags;
    for (uint32_t row = 0; row < 3u * sizeof STORIES / sizeof STORIES[0]; row++) {
        way_flags = FLAGS[row % 3u];
        way_judge(test, STORIES[row / 3u]);
    }
    way_flags = both;
}

CTEST_SUITE("posting_way_out",
            {"of_a_rejected_text_whatever_the_channel_can", t_way_out_of_a_rejected_text_whatever_the_channel_can},
            {"when_the_number_of_a_live_post_is_not_known", t_way_out_when_the_number_of_a_live_post_is_not_known},
            {"out_of_every_state_of_a_sending_and_every_named_step_works",
             t_way_out_of_every_state_of_a_sending_and_every_named_step_works},
            {"out_of_every_state_of_a_withdrawal_and_every_named_step_works",
             t_way_out_of_every_state_of_a_withdrawal_and_every_named_step_works},
            {"out_of_every_state_of_a_correction_and_every_named_step_works",
             t_way_out_of_every_state_of_a_correction_and_every_named_step_works},
            {"when_the_answer_comes_after_the_change", t_way_out_when_the_answer_comes_after_the_change},
            {"when_a_new_text_follows_a_lost_deletion", t_way_out_when_a_new_text_follows_a_lost_deletion},
            {"when_a_refused_deletion_is_repeated", t_way_out_when_a_refused_deletion_is_repeated},
            {"when_a_refused_change_is_corrected_by_hand", t_way_out_when_a_refused_change_is_corrected_by_hand})

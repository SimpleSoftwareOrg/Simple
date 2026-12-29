#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum {
    TRUTH_ACTS = 14,
    TRUTH_WORDS = 512,
    TRUTH_LINES = 1024,
    TRUTH_DAY_S = 86400,
    TRUTH_MINUTE_MS = 60000,
    TRUTH_ZONE_S = 7200,
    TRUTH_ID = 32,
    TRUTH_HASH = 64,
    TRUTH_CUT_MINUTES = 30
};

typedef enum truth_key { TRUTH_KEY_IN_BOOK = 0, TRUTH_KEY_BESIDE_BOOK = 1, TRUTH_KEY_IN_FILE = 2, TRUTH_KEY_NOWHERE = 3 } truth_key;

typedef struct truth_story {
    const char *name;
    const char *acts[TRUTH_ACTS];
} truth_story;

typedef struct truth_seen {
    uint32_t messages;
    keys_kit_outside outside;
    bool looked;
    bool promises;
    bool denies;
    bool doubts_key;
    bool is_later;
    bool by_hand;
    bool says_posted;
    bool row_stands;
    bool row_doubts;
    bool page_doubts;
    bool row_not_sent;
    bool page_not_sent;
    bool row_online;
    bool page_online;
    bool is_planned_row;
    uint8_t reserved[1];
} truth_seen;

typedef struct truth_verb {
    const char *word;
    bool (*run)(const char *rest);
} truth_verb;

static truth_seen seen;
static char truth_words[TRUTH_WORDS];
static char truth_answer[TRUTH_WORDS];

static long long truth_now(void) {
    return (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000);
}

static bool truth_ask(const char *action, const char *rest) {
    (void)snprintf(truth_words, sizeof truth_words, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, posts_kit_numbers[POSTS_KIT_WAITING], rest);
    return keys_kit_call("caller01", "posting", truth_words);
}

static bool truth_copy(const char *mark, char *into, size_t signs) {
    const char *place = strstr(keys_kit_reply, mark);
    if (place == NULL || strlen(place) < strlen(mark) + signs) return false;
    memcpy(into, place + strlen(mark), signs);
    into[signs] = '\0';
    return true;
}

static bool act_plan(const char *rest) {
    return posts_kit_plan(POSTS_KIT_WAITING, (uint32_t)strtoul(rest, NULL, 10));
}

static bool act_run(const char *rest) {
    return posts_kit_run((uint32_t)strtoul(rest, NULL, 10), TRUTH_MINUTE_MS);
}

static const char *const truth_channels[][2] = {
    {"off", "\"action\":\"switch_set\",\"channel\":1,\"enabled\":false"},
    {"on", "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"},
    {"disabled", "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"tg_main\""},
    {"by_hand", "\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\""},
    {"at_the_desk", "\"action\":\"channel_set\",\"channel\":1,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\""},
    {"no_place", "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[]"},
    {"short", "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
              "\"text_max_chars\":10,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":0"},
    {"can_change", "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                   "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":3"}};

static bool act_channel(const char *rest) {
    for (size_t index = 0; index < sizeof truth_channels / sizeof *truth_channels; index++) {
        if (strcmp(truth_channels[index][0], rest) == 0) return posts_kit_call(truth_channels[index][1]);
    }
    return false;
}

static bool act_do(const char *rest) {
    return truth_ask(rest, "");
}

static bool act_text(const char *rest) {
    static char more[TRUTH_WORDS / 2];
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", rest);
    return truth_ask("edit", more);
}

static bool act_approve(const char *rest) {
    char hash[TRUTH_HASH + 1];
    char more[TRUTH_HASH + 32];
    (void)rest;
    if (!truth_ask("show", "") || !truth_copy("content_hash: ", hash, TRUTH_HASH)) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    return truth_ask("approve", more);
}

static bool act_answer(const char *rest) {
    static const char pause[] = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":600}}";
    const bool refuses = strcmp(rest, "refused") == 0;
    (void)snprintf(truth_answer, sizeof truth_answer, "%s", refuses ? "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: not here\"}" : pause);
    keys_kit_sent.lost = strcmp(rest, "lost") == 0;
    keys_kit_sent.wrong = refuses || strcmp(rest, "pause") == 0 ? truth_answer : NULL;
    return true;
}

static bool act_key(const char *rest) {
    return strcmp(rest, "off") == 0 ? keys_kit_change("POST", "/remove", "") == 200 : keys_kit_change("PUT", "", keys_kit_second) == 200;
}

static bool act_restart(const char *rest) {
    (void)rest;
    return keys_kit_restart();
}

static bool act_quiet(const char *rest) {
    char words[128];
    (void)snprintf(words, sizeof words, "\"action\":\"rule_set\",\"kind\":\"quiet_date_%s\",\"local_day\":%lld", rest,
                   (truth_now() + TRUTH_ZONE_S) / TRUTH_DAY_S);
    return posts_kit_call(words);
}

static void note_word(const char *outcome) {
    if (strcmp(outcome, "online") == 0) keys_kit_sent.outside = KEYS_KIT_ONLINE;
    if (strcmp(outcome, "not_online") == 0) keys_kit_sent.outside = KEYS_KIT_NOWHERE;
}

static bool act_say(const char *rest) {
    char pub[TRUTH_ID + 1];
    const bool is_change = strncmp(rest, "change ", 7) == 0;
    const char *outcome = is_change ? rest + 7 : rest;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"alerts\"") || !truth_copy("action=resolve pub_id=", pub, TRUTH_ID)) return false;
    (void)snprintf(truth_words, sizeof truth_words, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"", pub, outcome);
    if (!keys_kit_call("caller01", "posting", truth_words)) return false;
    if (!is_change) note_word(outcome);
    return true;
}

static bool says_one_of(const char *name, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        char word[TRUTH_ID];
        (void)snprintf(word, sizeof word, "%s\"", words[index]);
        if (posts_kit_fact(name, word)) return true;
    }
    return false;
}

static bool says_a_way(const char *const *ways, size_t count) {
    static const char *const silent[] = {"not_sure", "being_sent"};
    static const char *const holds[] = {"waits_for_the_others", "planned", "too_long"};
    const bool is_shown = seen.is_planned_row ? !says_one_of("state", silent, 2u) : says_one_of("state", holds, 3u);
    return is_shown && says_one_of("way_out", ways, count);
}

static bool says_doubt(void) {
    static const char *const states[] = {"not_sure", "being_sent"};
    static const char *const looks[] = {"post", "change", "deletion", "older", "lost", "settle"};
    static const char *const ways[] = {"old_online"};
    return says_one_of("state", states, 2u) || says_one_of("what", looks, 6u) || says_a_way(ways, 1u);
}

static bool says_online(void) {
    static const char *const looks[] = {"old_text", "left"};
    static const char *const states[] = {"still_online"};
    return says_one_of("what", looks, 2u) || says_one_of("state", states, 1u) || posts_kit_fact("left_there", "");
}

static void see_either(void) {
    static const char *const denies[] = {"disabled", "off", "stopped", "no_place", "old_online", "quiet_day", "paused", "no_yes", "too_long", "no_key", "not_allowed", "handed_over"};
    static const char *const unchecked[] = {"unchecked"};
    static const char *const later[] = {"later"};
    static const char *const by_hand[] = {"by_hand", "desk"};
    seen.denies = seen.denies || says_a_way(denies, sizeof denies / sizeof denies[0]);
    seen.doubts_key = seen.doubts_key || says_a_way(unchecked, 1u);
    seen.is_later = seen.is_later || says_a_way(later, 1u);
    seen.by_hand = seen.by_hand || says_one_of("state", by_hand, 1u) || says_a_way(by_hand, 2u);
    seen.says_posted = seen.says_posted || posts_kit_fact("state", "posted");
}

static void see_row(void) {
    seen.is_planned_row = page_kit_says("\"leaves_at\":");
    see_either();
    seen.promises = seen.is_planned_row && !says_doubt() && (posts_kit_fact("way_out", "itself") || page_kit_says("\"way_out\":null"));
    seen.row_stands = page_kit_says(posts_kit_numbers[POSTS_KIT_WAITING]);
    seen.row_doubts = says_doubt();
    seen.row_not_sent = seen.row_stands && page_kit_says("\"unsaid\":") && !posts_kit_fact("state", "") && !seen.is_planned_row;
    seen.row_online = says_online();
}

static void see_page(void) {
    seen.is_planned_row = false;
    see_either();
    seen.promises = seen.promises || posts_kit_fact("leaves", "goes");
    seen.page_doubts = says_doubt();
    seen.page_not_sent = posts_kit_fact("state", "not_sent");
    seen.page_online = says_online();
}

static bool act_look(const char *rest) {
    (void)rest;
    seen = (truth_seen){.looked = true, .messages = keys_kit_sent.messages, .outside = keys_kit_sent.outside};
    if (!posts_kit_look("/posts", "page01")) return false;
    see_row();
    if (!posts_kit_look_at(POSTS_KIT_WAITING, "page01")) return false;
    see_page();
    return true;
}

static const truth_verb truth_verbs[] = {{"plan", act_plan}, {"run", act_run}, {"channel", act_channel}, {"do", act_do},
                                         {"text", act_text}, {"approve", act_approve}, {"answer", act_answer}, {"key", act_key},
                                         {"restart", act_restart}, {"quiet", act_quiet}, {"say", act_say}, {"look", act_look}};

static bool truth_act(const char *act) {
    const size_t bytes = strcspn(act, " ");
    for (size_t index = 0; index < sizeof truth_verbs / sizeof *truth_verbs; index++) {
        const truth_verb *verb = &truth_verbs[index];
        if (strlen(verb->word) == bytes && strncmp(verb->word, act, bytes) == 0) return verb->run(act[bytes] == ' ' ? act + bytes + 1u : "");
    }
    return false;
}

static void judge_what_follows(ctest_t *test, const char *name) {
    const uint32_t sent = keys_kit_sent.messages - seen.messages;
    ctest_check(test, !seen.promises || sent > 0u, name, 1, "the page says it goes out, and nothing went out");
    ctest_check(test, sent == 0u || !seen.denies, name, 2, "the page says it does not go out, and it went out");
    ctest_check(test, sent == 0u || seen.promises || seen.is_later || seen.doubts_key, name, 3, "it went out, and the page had not said so");
}

static void judge_what_is_online(ctest_t *test, const char *name) {
    const bool is_maybe = seen.outside == KEYS_KIT_MAYBE;
    const bool is_there = seen.outside == KEYS_KIT_ONLINE;
    ctest_check(test, !seen.by_hand || seen.outside == KEYS_KIT_NOWHERE, name, 4, "by hand, over a message that is or may be online");
    ctest_check(test, !is_maybe || seen.page_doubts, name, 5, "the page of the post does not say that it may be online");
    ctest_check(test, !is_maybe || !seen.row_stands || seen.row_doubts, name, 6, "the row does not say that it may be online");
    ctest_check(test, !seen.says_posted || seen.outside != KEYS_KIT_NOWHERE, name, 7, "posted, over a message that is gone");
    ctest_check(test, !is_there || !seen.row_not_sent || seen.row_online, name, 8, "the row says not sent and not that the old text is online");
    ctest_check(test, !is_there || !seen.page_not_sent || seen.page_online, name, 9, "the page says not sent and not that the old text is online");
}

static bool act_cut(const char *rest) {
    keys_kit_sent.dies = true;
    if (*rest != '\0') (void)truth_act(rest);
    for (uint32_t minute = 0; minute < TRUTH_CUT_MINUTES && hostsim_running(&clubd_kit_sim); minute++) (void)hostsim_run_for(&clubd_kit_sim, TRUTH_MINUTE_MS);
    keys_kit_sent.outside = KEYS_KIT_MAYBE;
    return keys_kit_start_after_a_stop();
}

static bool truth_step(const char *act) {
    return strncmp(act, "cut", 3) == 0 ? act_cut(act[3] == ' ' ? act + 4 : "") : truth_act(act);
}

static void truth_settle(ctest_t *test, const char *name) {
    if (!seen.looked) return;
    judge_what_follows(test, name);
    judge_what_is_online(test, name);
    seen.looked = false;
}

static bool is_by_itself(const char *act) {
    return strncmp(act, "run ", 4) == 0 || strncmp(act, "answer ", 7) == 0 || strcmp(act, "restart") == 0 || strcmp(act, "cut") == 0;
}

static bool truth_start(truth_key key) {
    static char lines[TRUTH_LINES];
    const bool in_file = key == TRUTH_KEY_BESIDE_BOOK || key == TRUTH_KEY_IN_FILE;
    const char *const book = key == TRUTH_KEY_IN_FILE ? "" : keys_kit_lines;
    const char *const hosts = "\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";
    if (in_file) (void)snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%sTELEGRAM_BOT_TOKEN=%s%s", book, keys_kit_first, hosts);
    else (void)snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", book);
    return page_kit_start(lines);
}

static bool truth_club(truth_key key) {
    static const char zone[] = "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                               "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1";
    if (!truth_start(key) || !page_kit_club() || !keys_kit_channel_ready() || !posts_kit_call(zone)) return false;
    return key != TRUTH_KEY_IN_BOOK || keys_kit_change("PUT", "", keys_kit_first) == 200;
}

static bool truth_open(truth_key key) {
    seen = (truth_seen){.looked = false};
    if (!truth_club(key)) return false;
    (void)snprintf(truth_words, sizeof truth_words, "\"action\":\"compose\",\"key\":\"one\",\"channel\":1,\"lang\":\"en\",\"brand\":1,"
                                                   "\"start_utc\":%lld,\"text\":\"%s\"", truth_now() + TRUTH_DAY_S, "A quiet evening with one lamp.");
    return posts_kit_call(truth_words) && truth_copy("post: ", posts_kit_numbers[POSTS_KIT_WAITING], TRUTH_ID);
}

static void truth_tell(ctest_t *test, truth_key key, const truth_story *story) {
    ctest_check(test, truth_open(key), story->name, 0, "the club opens");
    for (uint32_t index = 0; index < TRUTH_ACTS && story->acts[index] != NULL; index++) {
        if (!is_by_itself(story->acts[index])) truth_settle(test, story->name);
        ctest_check(test, truth_step(story->acts[index]), story->name, 0, story->acts[index]);
    }
    truth_settle(test, story->name);
}

static void truth_tell_all(ctest_t *test, const truth_story *stories, size_t count) {
    for (size_t index = 0; index < count; index++) truth_tell(test, TRUTH_KEY_IN_BOOK, &stories[index]);
}

static void t_a_time_that_is_named_is_kept(ctest_t *test) {
    static const truth_story stories[] = {
        {"nothing holds it", {"plan 3600", "look", "run 70", "look"}},
        {"switched off", {"plan 3600", "channel off", "look", "run 70", "look"}},
        {"switched off first", {"channel off", "plan 3600", "look", "run 70", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_channel_off_and_on_or_disabled_is_said(ctest_t *test) {
    static const truth_story stories[] = {
        {"off and on", {"plan 3600", "channel off", "channel on", "look", "run 70"}},
        {"disabled", {"plan 3600", "channel disabled", "look", "run 70", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_channel_worked_by_a_person_is_said(ctest_t *test) {
    static const truth_story stories[] = {
        {"worked by hand", {"plan 3600", "channel by_hand", "look", "run 70", "look"}},
        {"at the desk", {"plan 3600", "channel at_the_desk", "look", "run 70", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_what_else_holds_a_post_is_said(ctest_t *test) {
    static const truth_story stories[] = {
        {"no place", {"plan 3600", "channel no_place", "look", "run 70", "look"}},
        {"a quiet day", {"plan 3600", "quiet add", "look", "run 70", "look"}},
        {"a quiet day no more", {"plan 3600", "quiet add", "quiet remove", "look", "run 70"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_text_too_long_and_a_key_removed_are_said(ctest_t *test) {
    static const truth_story stories[] = {
        {"too long", {"plan 3600", "channel short", "look", "run 70", "look"}},
        {"the key removed", {"plan 3600", "key off", "look", "run 70", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_key_set_again_and_a_post_taken_back_are_said(ctest_t *test) {
    static const truth_story stories[] = {
        {"the key set again", {"plan 3600", "key off", "key on", "look", "run 70"}},
        {"taken back", {"plan 3600", "do withdraw", "look", "run 70", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_key_beside_the_book_counts(ctest_t *test) {
    static const truth_story stories[] = {{"the key beside the book", {"plan 3600", "look", "run 70", "look"}},
                                          {"beside the book, restart", {"plan 3600", "restart", "look", "run 70"}},
                                          {"in the book, restart", {"plan 3600", "restart", "look", "run 70"}}};
    static const truth_key keys[] = {TRUTH_KEY_BESIDE_BOOK, TRUTH_KEY_BESIDE_BOOK, TRUTH_KEY_IN_BOOK};
    for (size_t index = 0; index < sizeof stories / sizeof *stories; index++) truth_tell(test, keys[index], &stories[index]);
}

static void t_a_key_in_the_file_counts(ctest_t *test) {
    static const truth_story stories[] = {{"the key only in the file", {"plan 3600", "look", "run 70", "look"}},
                                          {"only in the file, restart", {"plan 3600", "restart", "look", "run 70"}},
                                          {"no key at all", {"plan 3600", "look", "run 70", "look"}}};
    static const truth_key keys[] = {TRUTH_KEY_IN_FILE, TRUTH_KEY_IN_FILE, TRUTH_KEY_NOWHERE};
    for (size_t index = 0; index < sizeof stories / sizeof *stories; index++) truth_tell(test, keys[index], &stories[index]);
}

static void t_a_pause_ends_by_itself(ctest_t *test) {
    static const truth_story stories[] = {{"a pause", {"plan 120", "answer pause", "run 4", "answer good", "look", "run 90", "look"}},
                                          {"a pause, restart", {"plan 120", "answer pause", "run 4", "answer good", "restart", "look", "run 90"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_lost_answer_is_a_doubt(ctest_t *test) {
    static const truth_story stories[] = {
        {"lost", {"plan 120", "answer lost", "run 12", "look", "answer good", "run 60", "look"}},
        {"lost, restart", {"plan 120", "answer lost", "run 12", "restart", "look"}},
        {"lost, switched off", {"plan 120", "answer lost", "run 12", "channel off", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_lost_answer_stays_a_doubt_by_hand_and_taken_back(ctest_t *test) {
    static const truth_story stories[] = {
        {"lost, by hand from now on", {"plan 120", "answer lost", "run 12", "channel by_hand", "look"}},
        {"lost, taken back", {"plan 120", "answer lost", "run 12", "do withdraw", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_lost_change_and_a_lost_deletion_are_a_doubt(ctest_t *test) {
    static const truth_story stories[] = {
        {"the change lost",
         {"channel can_change", "plan 120", "run 12", "text New words here.", "answer lost", "approve", "run 12", "look"}},
        {"the deletion lost", {"channel can_change", "plan 120", "run 12", "answer lost", "do withdraw", "run 12", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_stop_in_the_middle_of_sending_is_a_doubt(ctest_t *test) {
    static const truth_story stories[] = {
        {"stopped in the air", {"plan 120", "cut", "look", "run 60", "look"}},
        {"stopped in the air, switched off", {"plan 120", "cut", "channel off", "look"}},
        {"stopped in the air, taken back", {"plan 120", "cut", "do withdraw", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_second_stop_and_a_stopped_change_are_a_doubt(ctest_t *test) {
    static const truth_story stories[] = {
        {"stopped in the air, stopped again", {"plan 120", "cut", "restart", "look", "run 60", "look"}},
        {"the change stopped",
         {"channel can_change", "plan 120", "run 12", "text New words here.", "cut approve", "look", "run 60", "look"}},
        {"the deletion stopped", {"channel can_change", "plan 120", "run 12", "cut do withdraw", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_the_word_of_a_person_stands(ctest_t *test) {
    static const truth_story stories[] = {
        {"it is online", {"plan 120", "answer lost", "run 12", "answer good", "say online", "look", "run 60", "look"}},
        {"it is online, restart", {"plan 120", "answer lost", "run 12", "say online", "restart", "look"}},
        {"it is not online",
         {"plan 120", "answer lost", "run 12", "answer good", "say not_online", "look", "run 60", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_the_word_of_a_person_stands_after_a_restart(ctest_t *test) {
    static const truth_story stories[] = {
        {"it is not online, restart", {"plan 120", "answer lost", "run 12", "say not_online", "restart", "look"}},
        {"send it again", {"plan 120", "answer lost", "run 12", "answer good", "say send_again", "run 2", "look", "run 60"}},
        {"taken back, not online", {"plan 120", "answer lost", "run 12", "do withdraw", "say not_online", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_change_that_fails_leaves_the_old_text_online(ctest_t *test) {
    static const truth_story stories[] = {
        {"the change refused",
         {"channel can_change", "plan 120", "run 12", "text New words here.", "answer refused", "approve", "run 12", "look", "answer good", "run 60", "look"}},
        {"refused, restart", {"channel can_change", "plan 120", "run 12", "text New words here.", "answer refused", "approve", "run 12", "restart", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_a_change_that_did_not_arrive_leaves_the_old_text_online(ctest_t *test) {
    static const truth_story stories[] = {
        {"it did not arrive",
         {"channel can_change", "plan 120", "run 12", "text New words here.", "answer lost", "approve", "run 12", "say change not_online", "look"}},
        {"by hand from now on", {"channel can_change", "plan 120", "run 12", "text New words here.", "channel by_hand", "approve", "run 12", "look"}},
        {"the change arrives", {"channel can_change", "plan 120", "run 12", "text New words here.", "approve", "run 12", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_what_is_gone_is_not_posted(ctest_t *test) {
    static const truth_story stories[] = {
        {"deleted", {"channel can_change", "plan 120", "run 12", "do withdraw", "run 12", "look"}},
        {"deleted, restart", {"channel can_change", "plan 120", "run 12", "do withdraw", "run 12", "restart", "look"}},
        {"deleted by hand",
         {"channel can_change", "plan 120", "run 12", "answer refused", "do withdraw", "run 12", "say not_online", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void t_what_is_gone_late_or_by_hand_is_not_posted(ctest_t *test) {
    static const truth_story stories[] = {
        {"deleted late",
         {"channel can_change", "plan 120", "run 12", "channel off", "do withdraw", "look", "channel on", "run 12", "look"}},
        {"the channel cannot", {"plan 120", "run 12", "do withdraw", "say not_online", "look"}}};
    truth_tell_all(test, stories, sizeof stories / sizeof *stories);
}

static void truth_listed(ctest_t *test, const truth_story *story) {
    truth_tell(test, TRUTH_KEY_IN_BOOK, story);
    ctest_check(test, seen.row_stands && seen.row_online, story->name, 10, "taken back, still on the channel, and no row says so");
}

static void t_a_message_that_should_be_gone_is_on_the_list(ctest_t *test) {
    static const truth_story stories[] = {{"the deletion refused",
     {"channel can_change", "plan 120", "run 12", "answer refused", "do withdraw", "run 12", "look"}},
                                          {"the channel cannot delete", {"plan 120", "run 12", "do withdraw", "look"}}};
    for (size_t index = 0; index < sizeof stories / sizeof *stories; index++) truth_listed(test, &stories[index]);
}

CTEST_SUITE("clubd_page_posts_truth", {"a_time_that_is_named_is_kept", t_a_time_that_is_named_is_kept},
            {"a_channel_off_and_on_or_disabled_is_said", t_a_channel_off_and_on_or_disabled_is_said},
            {"a_channel_worked_by_a_person_is_said", t_a_channel_worked_by_a_person_is_said},
            {"what_else_holds_a_post_is_said", t_what_else_holds_a_post_is_said},
            {"a_text_too_long_and_a_key_removed_are_said", t_a_text_too_long_and_a_key_removed_are_said},
            {"a_key_set_again_and_a_post_taken_back_are_said", t_a_key_set_again_and_a_post_taken_back_are_said},
            {"a_key_beside_the_book_counts", t_a_key_beside_the_book_counts},
            {"a_key_in_the_file_counts", t_a_key_in_the_file_counts},
            {"a_pause_ends_by_itself", t_a_pause_ends_by_itself},
            {"a_lost_answer_is_a_doubt", t_a_lost_answer_is_a_doubt},
            {"a_lost_answer_stays_a_doubt_by_hand_and_taken_back", t_a_lost_answer_stays_a_doubt_by_hand_and_taken_back},
            {"a_lost_change_and_a_lost_deletion_are_a_doubt", t_a_lost_change_and_a_lost_deletion_are_a_doubt},
            {"a_stop_in_the_middle_of_sending_is_a_doubt", t_a_stop_in_the_middle_of_sending_is_a_doubt},
            {"a_second_stop_and_a_stopped_change_are_a_doubt", t_a_second_stop_and_a_stopped_change_are_a_doubt},
            {"the_word_of_a_person_stands", t_the_word_of_a_person_stands},
            {"the_word_of_a_person_stands_after_a_restart", t_the_word_of_a_person_stands_after_a_restart},
            {"a_change_that_fails_leaves_the_old_text_online", t_a_change_that_fails_leaves_the_old_text_online},
            {"a_change_that_did_not_arrive_leaves_the_old_text_online", t_a_change_that_did_not_arrive_leaves_the_old_text_online},
            {"what_is_gone_is_not_posted", t_what_is_gone_is_not_posted},
            {"what_is_gone_late_or_by_hand_is_not_posted", t_what_is_gone_late_or_by_hand_is_not_posted},
            {"a_message_that_should_be_gone_is_on_the_list", t_a_message_that_should_be_gone_is_on_the_list})

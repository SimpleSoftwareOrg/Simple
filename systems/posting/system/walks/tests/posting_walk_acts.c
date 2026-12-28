#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

typedef struct walk_letter {
    char letter;
    bool (*act)(ctest_t *test);
} walk_letter;

void walk_name_post(char post_hex[WALK_HEX]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    if (walk_now()->kind != 0 && walk_now()->kind != WALK_FOR_LATER && walk_now()->kind != WALK_IN_A_WEEK) posting_bench_id(post_id, 0x10u, APPROVAL_KIT_EVENT);
    else (void)drafting_post_id(event_id, walk_now()->channel, "en", post_id);
    walk_hex(post_id, post_hex);
}

bool walk_is_of_another_post(const char *row) {
    char post_hex[WALK_HEX];
    if (!walk_has_no_event() && walk_now()->kind != WALK_BY_HAND) return false;
    if (strstr(row, "draft") == NULL && strncmp(row, "post ", 5) != 0) return false;
    walk_name_post(post_hex);
    return strstr(row, post_hex) == NULL;
}

bool walk_post_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[512];
    char post_hex[WALK_HEX];
    walk_name_post(post_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", post_hex, more);
    return approval_kit_tool(test, tool, args);
}

static bool walk_answered(ctest_t *test, walk_answer answer) {
    walk_run();
    return walk_answer_call(test, answer);
}

static bool walk_ok(ctest_t *test) {
    return walk_answered(test, WALK_OK);
}

static bool walk_refused(ctest_t *test) {
    return walk_answered(test, WALK_REFUSED);
}

static bool walk_lost(ctest_t *test) {
    return walk_answered(test, WALK_LOST_UNDONE);
}

static bool walk_lost_but_done(ctest_t *test) {
    return walk_answered(test, WALK_LOST_BUT_DONE);
}

static bool walk_call_goes(ctest_t *test) {
    (void)test;
    if (walk_now()->call.is_open != 0) return false;
    walk_run();
    return walk_now()->call.is_open != 0;
}

static bool walk_show(ctest_t *test) {
    static const char label[] = "content_hash: ";
    walk_world *world = walk_now();
    const char *found;
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    (void)snprintf(world->shown, sizeof world->shown, "%s", approval_kit_reply());
    found = strstr(world->shown, label);
    world->has_shown = found != NULL ? 1 : 0;
    world->shown_version = world->version;
    world->shown_place = world->place;
    if (found != NULL) (void)snprintf(world->hash, sizeof world->hash, "%.64s", found + strlen(label));
    return found != NULL;
}

static bool walk_line_changed(const char *label, const char *now) {
    const char *before = strstr(walk_now()->shown, label);
    const char *after = strstr(now, label);
    size_t length = 0;
    if (before == NULL || after == NULL) return before != after;
    length = strcspn(before + 1, "\n");
    return length != strcspn(after + 1, "\n") || memcmp(before + 1, after + 1, length) != 0;
}

uint32_t walk_shown_text(const char *shown) {
    const char *found = strstr(shown, "\ntext:\nText number ");
    size_t skip = strlen("\ntext:\nText number ");
    if (found == NULL) {
        found = strstr(shown, "\ntext:\nOk ");
        skip = strlen("\ntext:\nOk ");
    }
    return found == NULL ? 0 : posting_kit_u32(strtoul(found + skip, NULL, 10));
}

static const char *walk_other_than_shown(ctest_t *test) {
    static const char *const LABELS[] = {"\ntitle: ", "\nstarts: ", "\nends: ", "\nbutton: ", "\nplace: ", "\nimage: "};
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    if (walk_now()->place != walk_now()->shown_place) return "the destination";
    if (walk_shown_text(approval_kit_reply()) != walk_shown_text(walk_now()->shown)) return "the text";
    for (size_t index = 0; index < sizeof LABELS / sizeof LABELS[0]; index++) {
        if (walk_line_changed(LABELS[index], approval_kit_reply())) return LABELS[index] + 1;
    }
    return NULL;
}

static bool walk_approve_shown(ctest_t *test) {
    char more[96];
    walk_world *world = walk_now();
    const char *other;
    if (world->has_shown == 0) return false;
    other = walk_other_than_shown(test);
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", world->hash);
    if (!walk_post_tool(test, POSTING_TOOL_APPROVE, more)) return false;
    if (other != NULL) walk_note(WALK_RULE_SHOWN, "approved, but this was shown otherwise: ", other);
    walk_approved_as_shown();
    return true;
}

static bool walk_approve(ctest_t *test) {
    return walk_show(test) && walk_approve_shown(test);
}

static bool walk_needs_short_text(void) {
    const walk_world *world = walk_now();
    return (world->text_max != 0u && world->text_max < 16u) || walk_rule_word_is_set("number");
}

static bool walk_edit(ctest_t *test) {
    char more[64];
    walk_world *world = walk_now();
    if (walk_needs_short_text()) {
        (void)snprintf(more, sizeof more, ",\"text\":\"Ok %u\"", (unsigned)world->texts + 1u);
    } else {
        (void)snprintf(more, sizeof more, ",\"text\":\"Text number %u\"", (unsigned)world->texts + 1u);
    }
    if (!walk_post_tool(test, POSTING_TOOL_EDIT, more)) return false;
    world->texts += 1u;
    world->draft_text = world->texts;
    world->is_rejected = 0;
    world->is_told = 0;
    world->is_unapproved = 1;
    return true;
}

static bool walk_says_old_stays(const char *reply) {
    return strstr(reply, "stays online") != NULL || strstr(reply, "stays as it is") != NULL;
}

static bool walk_reject(ctest_t *test) {
    const uint32_t before = walk_now()->approved_text;
    if (!walk_post_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\"")) return false;
    walk_give_up_what_waits();
    if (walk_now()->approved_text != before && !walk_is_to_go()) {
        if (!walk_says_old_stays(approval_kit_reply())) {
            walk_note(WALK_RULE_LOST_POST, "reject dropped a waiting text without saying the old text stays online", "");
        }
        walk_now()->check_reject_show = 1u;
    }
    walk_now()->is_rejected = 1;
    walk_now()->is_unapproved = 0;
    return true;
}

static bool walk_withdraw(ctest_t *test) {
    const uint32_t before = walk_now()->read_to;
    if (!walk_post_tool(test, POSTING_TOOL_WITHDRAW, "")) return false;
    posting_kit_true(test, walk_now()->read_to == before, __LINE__);
    walk_take_back();
    return true;
}

static bool walk_schedule_now(ctest_t *test) {
    return walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
}

static bool walk_schedule_anew(ctest_t *test) {
    char more[48];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)walk_clock() + WALK_ANEW_S);
    return walk_post_tool(test, POSTING_TOOL_SCHEDULE, more);
}

static bool walk_event_is(ctest_t *test, uint8_t status) {
    walk_now()->status = status;
    if (status == WALK_CANCELLED) walk_all_may_go();
    approval_kit_event(test, walk_now()->start_utc, status);
    return true;
}

static void walk_event_changed(void) {
    walk_world *world = walk_now();
    world->version += 1u;
    if (walk_online() > 0) world->is_rejected = 0;
}

static bool walk_move(ctest_t *test) {
    if (walk_now()->status == WALK_REMOVED) return false;
    walk_now()->start_utc += 3600;
    walk_event_changed();
    return walk_event_is(test, walk_now()->status);
}

static bool walk_hide(ctest_t *test) {
    return walk_now()->status == WALK_PUBLISHED && walk_event_is(test, WALK_HIDDEN);
}

static bool walk_complete(ctest_t *test) {
    return walk_now()->status == WALK_PUBLISHED && walk_event_is(test, WALK_COMPLETED);
}

static bool walk_publish(ctest_t *test) {
    const uint8_t status = walk_now()->status;
    return (status == WALK_HIDDEN || status == WALK_COMPLETED) && walk_event_is(test, WALK_PUBLISHED);
}

static bool walk_cancel(ctest_t *test) {
    if (walk_now()->status == WALK_CANCELLED || walk_now()->status == WALK_REMOVED) return false;
    return walk_event_is(test, WALK_CANCELLED);
}

static bool walk_remove(ctest_t *test) {
    if (walk_now()->status == WALK_REMOVED) return false;
    walk_now()->status = WALK_REMOVED;
    walk_all_may_go();
    approval_kit_remove_event(test);
    return true;
}

static bool walk_rename(ctest_t *test) {
    char name[32];
    if (walk_now()->status == WALK_REMOVED) return false;
    walk_now()->names += 1u;
    walk_event_changed();
    (void)snprintf(name, sizeof name, "Winter Show %u", (unsigned)walk_now()->names);
    approval_kit_name(test, name);
    return true;
}

static void walk_channel_goes_by(ctest_t *test, uint8_t mode) {
    static const char name[] = "chan";
    unsigned char room[sizeof(editorial_channel_set) + sizeof name - 1u] = {0};
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = mode, .enabled = 1, .lang_count = 1, .name_bytes = sizeof name - 1u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, name, sizeof name - 1u);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE, __LINE__);
}

static bool walk_channel_is(ctest_t *test, uint16_t flags) {
    const uint8_t mode = walk_now()->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API;
    const uint8_t channel = walk_now()->channel;
    const e2e_chan_spec chan = {.channel = channel, .mode = mode, .service = channel, .flags = flags, .image_max = 4,
                                .outcome_class = channel == WALK_GOOGLE || channel == WALK_FACEBOOK ? 1 : 2};
    if (walk_now()->text_max != 0) walk_channel_desc_set(test, flags, mode);
    else posting_kit_i64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE, __LINE__);
    if (walk_now()->is_left_alone != 0) walk_channel_goes_by(test, mode);
    return true;
}

static bool walk_channel_keeps(ctest_t *test, uint16_t flags) {
    if (walk_now()->flags == flags) return false;
    walk_now()->flags = flags;
    return walk_channel_is(test, flags);
}

static bool walk_goes_by_mode(ctest_t *test, uint8_t is_by_hand) {
    if (walk_now()->is_by_hand == is_by_hand) return false;
    walk_now()->is_by_hand = is_by_hand;
    return walk_channel_is(test, walk_now()->flags);
}

static bool walk_worked_by_hand(ctest_t *test) {
    if (walk_now()->is_by_hand != 0) return false;
    walk_now()->is_left_alone = 1;
    walk_now()->has_pack = 0;
    walk_now()->is_named = 0;
    return walk_goes_by_mode(test, 1);
}

static bool walk_back_at_the_api(ctest_t *test) {
    if (walk_now()->is_by_hand == 0) return false;
    walk_set_descriptor(test, 0);
    if (!walk_switch_back(test)) return false;
    if (walk_now()->is_off == 0) posting_kit_i64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 1u), EVSTEP_DONE, __LINE__);
    return true;
}

static bool walk_loses_its_edit(ctest_t *test) {
    return walk_channel_keeps(test, walk_now()->flags & EDITORIAL_CHAN_CAN_DELETE);
}

static bool walk_loses_its_deletion(ctest_t *test) {
    return walk_channel_keeps(test, walk_now()->flags & EDITORIAL_CHAN_CAN_EDIT);
}

static bool walk_time_to(int64_t utc) {
    const int64_t now = walk_clock();
    if (now >= utc) return false;
    walk_pass(posting_kit_seconds(utc - now));
    for (uint32_t turn = 0; walk_now()->is_by_hand != 0 && turn < 2u; turn++) walk_pass(1u);
    return true;
}

static bool walk_begins(ctest_t *test) {
    if (walk_now()->call.is_open == 0) (void)walk_week_goes_out(test);
    return walk_time_to(walk_now()->start_utc + 60);
}

static bool walk_is_over(ctest_t *test) {
    (void)test;
    return walk_time_to(walk_now()->start_utc + WALK_LENGTH_S + 60);
}

static bool walk_restart(ctest_t *test) {
    if (walk_now()->call.is_open != 0) walk_lose_the_call(0);
    approval_kit_restart(test);
    return true;
}

static bool walk_restart_after_it_was_done(ctest_t *test) {
    if (walk_now()->call.is_open == 0) return false;
    walk_lose_the_call(1);
    approval_kit_restart(test);
    return true;
}

static bool walk_edit_price(ctest_t *test) {
    char more[64];
    walk_world *world = walk_now();
    (void)snprintf(more, sizeof more, ",\"text\":\"Text number %u 10 EUR\"", (unsigned)world->texts + 1u);
    if (!walk_post_tool(test, POSTING_TOOL_EDIT, more)) return false;
    world->texts += 1u;
    world->draft_text = world->texts;
    world->is_rejected = 0;
    world->is_told = 0;
    world->is_unapproved = 1;
    return true;
}

static bool walk_ban_draft_word(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    const char *word = walk_now()->draft_text == 0u ? "dance" : "number";
    uint8_t word_len = posting_kit_u8(strlen(word));
    editorial_rule_term added = {.term_bytes = word_len};
    (void)test;
    if (walk_rule_word_is_set(word)) return false;
    memcpy(room, &added, sizeof added);
    memcpy(room + sizeof added, word, word_len);
    return posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                              posting_kit_u32(sizeof added + word_len)) == EVSTEP_DONE;
}

static bool walk_forbid_prices(ctest_t *test) {
    editorial_rule_cadence_set cadence = {.channel = walk_now()->channel, .max_per_day = 2u, .forbid_prices = 1u};
    (void)test;
    if (walk_rule_forbid_prices_is_set()) return false;
    return posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &cadence, sizeof cadence) == EVSTEP_DONE;
}

static const char WALK_SETTINGS[] = "VdGUCDIAomRHPkzEs<~^-qF";

static const walk_letter WALK_LETTERS[] = {
    {'c', walk_call_goes}, {'l', walk_ok}, {'f', walk_refused}, {'x', walk_lost}, {'y', walk_lost_but_done},
    {'v', walk_show}, {'b', walk_approve_shown}, {'a', walk_approve}, {'e', walk_edit}, {'r', walk_reject},
    {'w', walk_withdraw}, {'p', walk_schedule_now}, {'m', walk_move}, {'R', walk_rename}, {'H', walk_hide},
    {'E', walk_complete}, {'P', walk_publish}, {'k', walk_cancel}, {'z', walk_remove}, {'C', walk_loses_its_edit}, {'D', walk_loses_its_deletion},
    {'T', walk_begins}, {'O', walk_is_over}, {'S', walk_restart}, {'Y', walk_restart_after_it_was_done},
    {'N', walk_neighbour_approved}, {'X', walk_neighbour_withdrawn},
    {'B', walk_week_goes_out}, {'M', walk_somebody_posts_the_same},
    {'t', walk_twin_approved}, {'j', walk_twin_corrected}, {'i', walk_twin_withdrawn}, {'g', walk_twin_loses_an_answer}, {'o', walk_twin_is_switched},
    {'I', walk_worked_by_hand}, {'K', walk_open_the_pack}, {'L', walk_schedule_anew}, {'A', walk_back_at_the_api}, {'u', walk_answers_falsely},
    {'V', walk_place_changes}, {'d', walk_place_goes_away}, {'G', walk_place_on_a_wrong_route}, {'U', walk_place_is_set},
    {'q', walk_ban_draft_word}, {'J', walk_edit_price}, {'F', walk_forbid_prices},
    {'s', walk_switch_publishing}, {'<', walk_shorter_text_limit}, {'~', walk_quiet_day_added}, {'+', walk_schedule_another_day},
    {'^', walk_service_pause}, {'-', walk_unban_draft_word}};

static bool walk_do(ctest_t *test, const walk_letter *step) {
    const char letter = step->letter;
    const bool is_done = step->act(test);
    walk_judge_words("the tool: ", approval_kit_reply());
    if (!is_done || (strchr(WALK_SETTINGS, letter) != NULL && !walk_has_arrived(letter))) return false;
    walk_read_log();
    if (strchr("ab", letter) != NULL) walk_now()->has_pack = 0;
    if (strchr("eabw", letter) != NULL) walk_now()->check_reject_show = 0;
    if (walk_now()->is_by_hand == 0 && strchr("aberwpLmRHPkz", letter) != NULL) walk_now()->is_left_alone = 0;
    return true;
}

bool walk_act(ctest_t *test, char letter) {
    if (strchr("567890", letter) != NULL) return walk_held_act(test, letter);
    if (walk_has_no_event() && strchr("mRHEPkz", letter) != NULL) return false;
    for (size_t index = 0; index < sizeof WALK_LETTERS / sizeof WALK_LETTERS[0]; index++) {
        if (WALK_LETTERS[index].letter == letter) return walk_do(test, &WALK_LETTERS[index]);
    }
    return false;
}

void walk_judge_words(const char *where, const char *words) {
    static const char *const WORDS[] = {"event has begun", "event has already begun", "event is over"};
    if (!walk_has_no_event()) return;
    for (size_t index = 0; index < sizeof WORDS / sizeof WORDS[0]; index++) {
        const char *found = strstr(words, WORDS[index]);
        if (found != NULL) walk_note(WALK_RULE_NO_EVENT, where, found);
    }
}

void walk_draft_without_event(ctest_t *test, uint8_t channel, uint32_t number, const char *text) {
    static _Alignas(8) unsigned char room[sizeof(editorial_draft_wanted) + 32];
    const size_t length = strlen(text);
    editorial_draft_wanted draft = {.event_start_utc = APPROVAL_KIT_START, .revision = 1, .editor = APPROVAL_KIT_PERSON,
                                    .channel = channel, .brand = 1, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    if (length > sizeof room - sizeof draft) return;
    memcpy(&draft.text_bytes, &(uint16_t){posting_kit_u16(length)}, sizeof(uint16_t));
    posting_bench_id(draft.post_id, 0x10u, number);
    posting_bench_id(draft.event_id, 0x20u, number);
    posting_approval_mark_no_event(draft.event_id);
    memcpy(room, &draft, sizeof draft);
    memcpy(room + sizeof draft, text, length);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, room, posting_kit_u32(sizeof draft + length)),
                    EVSTEP_DONE, __LINE__);
}

static void walk_simple_drafts(ctest_t *test) {
    static _Alignas(8) unsigned char room[128];
    static const char text[] = "Come and dance";
    const editorial_channel_set channel = {.channel = walk_now()->channel, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 4};
    const editorial_route_set route = {.route_id = 1, .channel = walk_now()->channel, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}};
    calendar_event_content_set content = {.description_en_bytes = sizeof text - 1u};
    memcpy(room, &channel, sizeof channel);
    memcpy(room + sizeof channel, "chan", 4);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof channel + 4u), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_SET, &route, sizeof route), EVSTEP_DONE, __LINE__);
    posting_bench_id(content.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &content, sizeof content);
    memcpy(room + sizeof content, text, sizeof text - 1u);
    posting_kit_i64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, room,
                                            posting_kit_u32(sizeof content + sizeof text - 1u)), EVSTEP_DONE, __LINE__);
    approval_kit_event(test, walk_now()->start_utc, WALK_PUBLISHED);
}

static void walk_plan(ctest_t *test) {
    char more[48];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)POSTING_BENCH_START_UTC + (walk_now()->kind == WALK_FOR_LATER ? WALK_LATER_S : 60));
    posting_kit_true(test, walk_approve(test), __LINE__);
    if (!walk_is_in_a_week()) posting_kit_true(test, walk_post_tool(test, POSTING_TOOL_SCHEDULE, more), __LINE__);
    walk_now()->has_shown = 0;
    posting_kit_i64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 100), EVSTEP_DONE, __LINE__);
}

static void walk_open_world(ctest_t *test, uint8_t channel, uint8_t kind) {
    walk_world *world = walk_now();
    memset(world, 0, sizeof *world);
    world->test = test;
    world->start_utc = APPROVAL_KIT_START;
    world->status = WALK_PUBLISHED;
    world->kind = kind;
    world->channel = channel;
    world->flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    approval_kit_open(test, channel, world->flags);
}

static void walk_open(ctest_t *test, uint8_t channel, uint8_t kind, bool has_twin) {
    walk_open_world(test, channel, kind);
    if (kind == WALK_BY_HAND) approval_kit_schedule(test, walk_now()->channel, POSTING_BENCH_START_UTC + 50);
    if (walk_is_in_a_week()) walk_open_the_week(test);
    if (has_twin) walk_open_the_twin(test);
    if (walk_has_no_event()) walk_held_open(test);
    if (walk_has_no_event()) walk_draft_without_event(test, channel, APPROVAL_KIT_EVENT, "Come and dance");
    if (kind == 0 || kind == WALK_FOR_LATER || kind == WALK_IN_A_WEEK) walk_simple_drafts(test);
    if (kind != WALK_BY_HAND) walk_plan(test);
    posting_kit_true(test, walk_has_arrived(0), __LINE__);
    walk_read_log();
}

static bool walk_is_a_start(uint8_t channel, uint8_t kind) {
    return channel != WALK_GOOGLE || (kind != WALK_NO_EVENT && kind != WALK_WEEK_NO_EVENT);
}

static uint8_t walk_channel_of(char first) {
    if (first == '3') return WALK_GOOGLE;
    return first == '4' ? WALK_FACEBOOK : WALK_TELEGRAM;
}

bool walk_play(ctest_t *test, const char *story) {
    const uint8_t channel = walk_channel_of(story[0]);
    const bool has_twin = story[0] == '2';
    if (channel != WALK_TELEGRAM || has_twin) story++;
    const bool has_kind = story[0] != '\0' && strchr("hnWQZ", story[0]) != NULL;
    const uint8_t kind = has_kind ? (uint8_t)story[0] : 0u;
    if (!walk_is_a_start(channel, kind)) return false;
    walk_open(test, channel, kind, has_twin);
    for (const char *step = story + (has_kind ? 1 : 0); *step != '\0'; step++) {
        if (!walk_act(test, *step)) return false;
    }
    return true;
}

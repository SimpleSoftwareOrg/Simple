#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_KIT_H

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    WALK_MESSAGES = 8,
    WALK_LOST = 6,
    WALK_REPLY = 8192,
    WALK_HASH = 64,
    WALK_HEX = 2 * EDITORIAL_ID_BYTES + 1,
    WALK_FINDINGS = 8,
    WALK_WORDS = 320,
    WALK_TRAIL = 96,
    WALK_SAID = 480,
    WALK_TELEGRAM = 1,
    WALK_GOOGLE = 3,
    WALK_FACEBOOK = 4,
    WALK_TWIN_CHANNEL = 2,
    WALK_LENGTH_S = 7200,
    WALK_LATER_S = 3600,
    WALK_ANEW_S = 1800,
    WALK_DAY_S = 86400,
    WALK_HALF_HOUR_LOOKS = 40,
    WALK_LOOK_S = 60,
    WALK_FIRST_NUMBER = 42,
    WALK_BY_HAND = 'h',
    WALK_NO_EVENT = 'n',
    WALK_IN_A_WEEK = 'W',
    WALK_WEEK_NO_EVENT = 'Q',
    WALK_FOR_LATER = 'Z'
};

static const char WALK_NEIGHBOUR_TEXT[] = "Neighbour dances";

typedef enum walk_status {
    WALK_REMOVED = 0,
    WALK_PUBLISHED = 1,
    WALK_COMPLETED = 2,
    WALK_CANCELLED = 3,
    WALK_HIDDEN = 4
} walk_status;

typedef enum walk_neighbour {
    WALK_NEIGHBOUR_WAITS = 0,
    WALK_NEIGHBOUR_APPROVED = 1,
    WALK_NEIGHBOUR_WITHDRAWN = 2
} walk_neighbour;

typedef enum walk_place {
    WALK_PLACE_USUAL = 0,
    WALK_PLACE_OTHER = 1,
    WALK_PLACE_NONE = 2
} walk_place;

typedef enum walk_method {
    WALK_NO_CALL = 0,
    WALK_SEND = 1,
    WALK_EDIT = 2,
    WALK_DELETE = 3,
    WALK_LOOK = 4
} walk_method;

typedef enum walk_answer {
    WALK_OK = 0,
    WALK_REFUSED = 1,
    WALK_LOST_UNDONE = 2,
    WALK_LOST_BUT_DONE = 3
} walk_answer;

typedef enum walk_rule {
    WALK_RULE_SHOWN = 1,
    WALK_RULE_ONE_DELETION = 2,
    WALK_RULE_NOTHING_TO_DO = 3,
    WALK_RULE_DELETED_UNASKED = 4,
    WALK_RULE_SECOND_SEND = 5,
    WALK_RULE_WITHDRAW = 6,
    WALK_RULE_LOST_POST = 7,
    WALK_RULE_NAMED_STEP = 8,
    WALK_RULE_NO_END = 9,
    WALK_RULE_NO_EVENT = 10,
    WALK_RULE_WORKED_BY_HAND = 11
} walk_rule;

typedef struct walk_message {
    uint32_t number;
    uint32_t text;
    uint32_t version;
    uint8_t is_online;
    uint8_t is_asked_to_go;
    uint8_t may_go;
    uint8_t is_refused;
    uint8_t is_foreign;
    uint8_t is_taken_back;
    uint8_t place;
    uint8_t is_number_typed;
    int64_t made_utc;
    char said[WALK_SAID];
} walk_message;

typedef struct walk_call {
    uint64_t go_seq;
    uint32_t number;
    uint32_t text;
    uint32_t version;
    uint8_t method;
    uint8_t is_open;
    uint8_t was_done;
    uint8_t may_go;
    char pub_id[WALK_HEX];
    uint8_t is_photo;
    uint8_t is_taken_back;
    uint8_t place;
    char said[WALK_SAID];
} walk_call;

typedef struct walk_reply {
    uint32_t number;
    uint8_t method;
    bool is_gone;
    bool is_refused;
    bool is_photo;
} walk_reply;

typedef struct walk_finding {
    uint32_t rule;
    char words[WALK_WORDS];
    char trail[WALK_TRAIL];
} walk_finding;

typedef struct walk_twin {
    uint64_t go_seq;
    uint32_t texts;
    uint32_t approved;
    uint32_t online_text;
    uint32_t sent;
    uint8_t is_there;
    uint8_t is_open;
    uint8_t is_online;
    uint8_t is_withdrawn;
    uint8_t is_lost;
    uint8_t loses_next;
    uint8_t is_off;
    uint8_t method;
    char post_id[WALK_HEX];
    char pub_id[WALK_HEX];
    uint8_t reserved[1];
} walk_twin;

typedef struct walk_named {
    int64_t utc;
    uint32_t count;
    char title[96];
    uint8_t reserved[4];
} walk_named;

typedef struct walk_world {
    ctest_t *test;
    walk_message messages[WALK_MESSAGES];
    walk_finding findings[WALK_FINDINGS];
    walk_call lost[WALK_LOST];
    walk_call call;
    int64_t start_utc;
    int64_t planned_utc;
    int64_t pause_until_utc;
    int64_t week_start_utc;
    uint64_t look_seq;
    uint32_t message_count;
    uint32_t finding_count;
    uint32_t lost_count;
    uint32_t read_to;
    uint32_t texts;
    uint32_t names;
    uint32_t version;
    uint32_t deletions;
    uint32_t looked_at;
    uint32_t waited_for;
    uint32_t text_max;
    uint32_t draft_text;
    uint32_t approved_text;
    uint32_t shown_version;
    uint32_t approved_version;
    uint32_t text_before;
    uint32_t version_before;
    uint32_t week_version;
    uint32_t agreed_version;
    uint32_t agreed_version_before;
    uint32_t week_names;
    uint16_t flags;
    uint8_t status;
    uint8_t has_shown;
    uint8_t is_withdrawn;
    uint8_t is_rejected;
    uint8_t is_told;
    uint8_t is_unapproved;
    uint8_t is_approved_late;
    uint8_t neighbour_state;
    uint8_t neighbour_sent;
    uint8_t neighbour_calls;
    uint8_t channel;
    uint8_t operation;
    uint8_t is_looking;
    uint8_t is_by_hand;
    uint8_t is_left_alone;
    uint8_t has_pack;
    uint8_t is_ahead;
    uint8_t is_named;
    uint8_t has_lied;
    uint8_t hushed;
    uint8_t place;
    uint8_t shown_place;
    uint8_t approved_place;
    uint8_t place_before;
    uint8_t has_yes_before;
    uint8_t is_off;
    uint8_t is_quiet_day;
    uint8_t is_strict;
    uint8_t check_reject_show;
    uint8_t week_status;
    uint8_t has_week_other;
    walk_twin twin;
    uint8_t kind;
    uint8_t has_long_number;
    char neighbour[WALK_HEX];
    char started[WALK_HEX];
    char pack[WALK_HEX];
    char trail[WALK_TRAIL];
    char hash[WALK_HASH + 1];
    char shown[WALK_REPLY];
} walk_world;

__attribute__((warn_unused_result)) walk_world *walk_now(void);
void walk_note(uint32_t rule, const char *words, const char *more);
void walk_note_anyway(uint32_t rule, const char *words, const char *more);
void walk_read_log(void);
void walk_pass(uint32_t seconds);
__attribute__((warn_unused_result)) bool walk_is_own(const walk_message *message);
__attribute__((warn_unused_result)) uint32_t walk_own_number(void);
void walk_run(void);
__attribute__((warn_unused_result)) bool walk_answer_call(ctest_t *test, walk_answer answer);
void walk_lose_the_call(uint8_t was_done);
__attribute__((warn_unused_result)) walk_call *walk_open_loss(const char *pub_id);
__attribute__((warn_unused_result)) uint32_t walk_online(void);
__attribute__((warn_unused_result)) bool walk_event_is_over(void);
__attribute__((warn_unused_result)) int64_t walk_clock(void);
void walk_all_may_go(void);
void walk_take_back(void);
void walk_approved_as_shown(void);
void walk_give_up_what_waits(void);
__attribute__((warn_unused_result)) bool walk_is_wanted(void);
__attribute__((warn_unused_result)) bool walk_waits_for_approval(void);
__attribute__((warn_unused_result)) bool walk_is_to_go(void);
__attribute__((warn_unused_result)) bool walk_by_hand_is_fair(void);
__attribute__((warn_unused_result)) const char *walk_old_words(void);
void walk_judge_words_sent(const walk_call *call, const walk_message *message);
void walk_simple_has_seen(void);
void walk_delete_by_hand(uint32_t number);
void walk_correct_by_hand(void);
void walk_number_is_typed(void);
void walk_post_by_hand(void);
__attribute__((warn_unused_result)) bool walk_open_the_pack(ctest_t *test);
__attribute__((warn_unused_result)) const posting_bench_record *walk_pack_tool(ctest_t *test, uint8_t action, const char *args);
__attribute__((warn_unused_result)) bool walk_switch_back(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_answer_names(const char *answer, const walk_named *post);
__attribute__((warn_unused_result)) bool walk_is_excused(uint32_t rule);

void walk_name_post(char post_hex[WALK_HEX]);
void walk_hex(const uint8_t bytes[EDITORIAL_ID_BYTES], char words[WALK_HEX]);
__attribute__((warn_unused_result)) bool walk_has_no_event(void);
__attribute__((warn_unused_result)) bool walk_is_in_a_week(void);

void walk_open_the_week(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_neighbour_approved(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_neighbour_withdrawn(ctest_t *test);
void walk_wait_out_the_week(void);
__attribute__((warn_unused_result)) bool walk_week_goes_out(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_names_the_neighbour(const char *words);
__attribute__((warn_unused_result)) bool walk_is_the_neighbour(const char *words);
__attribute__((warn_unused_result)) bool walk_asks_for_the_neighbour(const char *row);
__attribute__((warn_unused_result)) bool walk_edit_neighbour(ctest_t *test, const char *row);
void walk_neighbour_sent(void);
void walk_answer_neighbour(void);
__attribute__((warn_unused_result)) bool walk_week_is_due(void);
__attribute__((warn_unused_result)) int64_t walk_goes_out_at(void);
__attribute__((warn_unused_result)) bool walk_week_is_left_behind(void);

void walk_read_call(walk_call *call, const char *bytes, size_t length);
void walk_name_message(char *name, size_t size, uint32_t number);
__attribute__((warn_unused_result)) uint32_t walk_number_of(const char *name);
__attribute__((warn_unused_result)) uint16_t walk_service_body(char *body, size_t size, const walk_reply *reply);
void walk_answer_look(void);
__attribute__((warn_unused_result)) bool walk_somebody_posts_the_same(ctest_t *test);
__attribute__((warn_unused_result)) evstep_rc walk_answer_to(uint64_t go_seq, const e2e_answer_spec *spec);

__attribute__((warn_unused_result)) bool walk_is_approved_for_here(void);
__attribute__((warn_unused_result)) const char *walk_chat_of(uint8_t place);
__attribute__((warn_unused_result)) bool walk_place_changes(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_place_goes_away(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_place_on_a_wrong_route(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_place_is_set(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_has_arrived(char letter);
__attribute__((warn_unused_result)) bool walk_is_main_chat(const char *bytes, size_t length);
void walk_judge_place(const walk_call *call, const walk_message *message, const char *bytes, size_t length);

void walk_open_the_twin(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_twin_approved(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_twin_corrected(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_twin_withdrawn(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_twin_loses_an_answer(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_twin_is_switched(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_is_of_the_twin(const char *words);
__attribute__((warn_unused_result)) bool walk_twin_started(const channels_started *started);
__attribute__((warn_unused_result)) bool walk_twin_reads(const char *bytes, size_t length);
void walk_answer_twin(void);
void walk_judge_twin(bool is_named);

void walk_draft_without_event(ctest_t *test, uint8_t channel, uint32_t number, const char *text);
void walk_week_rules(ctest_t *test, uint8_t channel);
__attribute__((warn_unused_result)) bool walk_post_tool(ctest_t *test, uint16_t tool, const char *more);
__attribute__((warn_unused_result)) uint32_t walk_shown_text(const char *shown);
void walk_judge_words(const char *where, const char *words);
__attribute__((warn_unused_result)) bool walk_is_of_another_post(const char *row);
__attribute__((warn_unused_result)) bool walk_answers_falsely(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_switch_publishing(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_shorter_text_limit(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_quiet_day_added(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_schedule_another_day(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_service_pause(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_unban_draft_word(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_rule_word_is_set(const char *word);
__attribute__((warn_unused_result)) bool walk_rule_forbid_prices_is_set(void);
void walk_channel_desc_set(ctest_t *test, uint16_t flags, uint8_t mode);
void walk_set_descriptor(ctest_t *test, uint8_t is_by_hand);
void walk_check_reject_show(void);
__attribute__((warn_unused_result)) bool walk_names_the_place(ctest_t *test, uint16_t tool);
__attribute__((warn_unused_result)) bool walk_approval_has_ended(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_settings_have_arrived(char letter);
__attribute__((warn_unused_result)) bool walk_is_paused_now(void);
__attribute__((warn_unused_result)) bool walk_is_held_now(void);
__attribute__((warn_unused_result)) bool walk_own_row_says(const char *words);
void walk_hear_by_hand(bool is_alert);
__attribute__((warn_unused_result)) const char *walk_wrong_by_hand(void);
__attribute__((warn_unused_result)) bool walk_may_be_made_by_hand(const char *row);
__attribute__((warn_unused_result)) bool walk_names_its_quiet_day(const char *row);
void walk_judge_settings_waiting(const char *waiting_reply, const char *alerts_reply);
void walk_judge_the_week(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_act(ctest_t *test, char letter);
void walk_open(ctest_t *test, uint8_t channel, uint8_t kind, bool has_twin);
void walk_open_with_long_numbers(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_play(ctest_t *test, const char *story);
__attribute__((warn_unused_result)) size_t walk_start_length(const char *story);
__attribute__((warn_unused_result)) bool walk_play_until(ctest_t *test, const char *story, char *refused);
void walk_held_open(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_later(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_rename(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_cancel(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_hide(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_remove(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_add_other(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_held_act(ctest_t *test, char letter);

#endif

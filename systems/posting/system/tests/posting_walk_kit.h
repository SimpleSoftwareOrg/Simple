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
    WALK_TOO_LONG_S = 4000,
    WALK_HALF_HOUR_LOOKS = 40,
    WALK_LOOK_S = 60,
    WALK_FIRST_NUMBER = 42,
    WALK_BY_HAND = 'h',
    WALK_NO_EVENT = 'n',
    WALK_IN_A_WEEK = 'W',
    WALK_WEEK_NO_EVENT = 'Q',
    WALK_FOR_LATER = 'Z',
    WALK_START = '^'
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
    WALK_RULE_WORKED_BY_HAND = 11,
    WALK_RULE_HELD = 12,
    WALK_RULE_APPROVER = 13,
    WALK_RULE_RESTART = 14
} walk_rule;

typedef enum walk_effect {
    WALK_HELD_ANYHOW = 1,
    WALK_HELD_FOR_ITS_PRICE = 2,
    WALK_HELD_TODAY = 3,
    WALK_HELD_FOR_ITS_EVENT = 4,
    WALK_HELD_EVERY_DAY = 5,
    WALK_RENEWS = 1,
    WALK_RENEWS_WHAT_WAITS = 2,
    WALK_RENEWS_A_DRAFT = 3,
    WALK_RENEWS_EVERY_KIND = 4,
    WALK_RENEWS_A_WAITING_DRAFT = 5
} walk_effect;

typedef struct walk_setting {
    char code;
    uint8_t held;
    uint8_t renews;
    uint8_t goes_back;
    bool (*change)(ctest_t *test, bool is_on);
    bool (*has_arrived)(bool is_on);
} walk_setting;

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
    uint32_t text_before;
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
    int64_t missed_utc;
    uint64_t look_seq;
    uint64_t notice_seq;
    uint64_t settings;
    uint64_t renewed;
    uint64_t chosen_settings;
    int64_t chosen_utc;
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
    uint32_t draft_text;
    uint32_t approved_text;
    uint32_t shown_version;
    uint32_t approved_version;
    uint32_t text_before;
    uint32_t version_before;
    uint32_t notices;
    uint32_t price_from;
    uint16_t flags;
    uint16_t zone_behind;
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
    char behind;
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
    uint8_t has_moved;
    walk_twin twin;
    char kind;
    char missed;
    char neighbour[WALK_HEX];
    char started[WALK_HEX];
    char pack[WALK_HEX];
    char trail[WALK_TRAIL];
    char hash[WALK_HASH + 1];
    char shown[WALK_REPLY];
} walk_world;

walk_world *walk_now(void);
void walk_note(uint32_t rule, const char *words, const char *more);
void walk_note_anyway(uint32_t rule, const char *words, const char *more);
void walk_read_log(void);
void walk_pass(uint32_t seconds);
bool walk_is_own(const walk_message *message);
uint32_t walk_own_number(void);
void walk_run(void);
bool walk_answer_call(ctest_t *test, walk_answer answer);
void walk_lose_the_call(uint8_t was_done);
walk_call *walk_open_loss(const char *pub_id);
uint32_t walk_online(void);
bool walk_event_is_over(void);
int64_t walk_clock(void);
void walk_all_may_go(void);
void walk_take_back(void);
void walk_approved_as_shown(void);
void walk_give_up_what_waits(void);
bool walk_is_wanted(void);
bool walk_waits_for_approval(void);
bool walk_is_to_go(void);
bool walk_by_hand_is_fair(void);
const char *walk_old_words(void);
void walk_judge_words_sent(const walk_call *call, const walk_message *message);
void walk_simple_has_seen(void);
void walk_delete_by_hand(uint32_t number);
void walk_correct_by_hand(void);
void walk_number_is_typed(void);
void walk_post_by_hand(void);
bool walk_open_the_pack(ctest_t *test);
bool walk_switch_back(ctest_t *test, uint16_t tool, const char *args);
bool walk_posts_the_pack(ctest_t *test);
bool walk_answer_names(const char *answer, const walk_named *post);
bool walk_is_excused(uint32_t rule);

void walk_name_post(char post_hex[WALK_HEX]);
void walk_hex(const uint8_t bytes[EDITORIAL_ID_BYTES], char words[WALK_HEX]);
bool walk_has_no_event(void);
bool walk_is_in_a_week(void);

void walk_open_the_week(ctest_t *test);
bool walk_neighbour_approved(ctest_t *test);
bool walk_neighbour_withdrawn(ctest_t *test);
bool walk_week_goes_out(ctest_t *test);
bool walk_names_the_neighbour(const char *words);
bool walk_is_the_neighbour(const char *words);
bool walk_asks_for_the_neighbour(const char *row);
void walk_neighbour_sent(void);
void walk_answer_neighbour(void);
bool walk_week_is_due(void);
int64_t walk_goes_out_at(void);
bool walk_week_is_left_behind(void);

void walk_read_call(walk_call *call, const char *bytes, size_t length);
void walk_name_message(char *name, size_t size, uint32_t number);
uint32_t walk_number_of(const char *name);
uint16_t walk_service_body(char *body, size_t size, const walk_reply *reply);
void walk_answer_look(void);
bool walk_somebody_posts_the_same(ctest_t *test);
evstep_rc walk_answer_to(uint64_t go_seq, const e2e_answer_spec *spec);

bool walk_is_approved_for_here(void);
const char *walk_chat_of(uint8_t place);
bool walk_place_changes(ctest_t *test);
bool walk_place_goes_away(ctest_t *test);
bool walk_place_on_a_wrong_route(ctest_t *test);
bool walk_place_is_set(ctest_t *test);
bool walk_has_arrived(char letter);
bool walk_is_main_chat(const char *bytes, size_t length);
void walk_judge_place(const walk_call *call, const walk_message *message, const char *bytes, size_t length);

void walk_open_the_twin(ctest_t *test);
bool walk_twin_approved(ctest_t *test);
bool walk_twin_corrected(ctest_t *test);
bool walk_twin_withdrawn(ctest_t *test);
bool walk_twin_loses_an_answer(ctest_t *test);
bool walk_twin_has_too_many_calls(void);
bool walk_twin_is_switched(ctest_t *test);
bool walk_is_of_the_twin(const char *words);
bool walk_twin_started(const channels_started *started);
bool walk_twin_reads(const char *bytes, size_t length);
void walk_answer_twin(void);
void walk_judge_twin(bool is_named);

void walk_draft_without_event(ctest_t *test, uint8_t channel, uint32_t number, const char *text);
void walk_week_rules(ctest_t *test, uint8_t channel);
bool walk_post_tool(ctest_t *test, uint16_t tool, const char *more);
uint32_t walk_shown_text(const char *shown);
void walk_judge_words(const char *where, const char *words);
bool walk_is_of_another_post(const char *row);
bool walk_answers_falsely(ctest_t *test);
bool walk_act(ctest_t *test, char letter);
void walk_event_changed(void);
void walk_make_an_owner(ctest_t *test);
bool walk_changes_a_setting(ctest_t *test, char code);
bool walk_is_held(void);
bool walk_setting_is_on(char code);
bool walk_settings_are_there(void);
bool walk_setting_tool(ctest_t *test, uint16_t tool, const char *args);
bool walk_setting_rule(ctest_t *test, const char *kind, const char *more);
bool walk_setting_descriptor(ctest_t *test, bool is_enabled, bool is_short);
const posting_content_event *walk_setting_event(void);
const walk_setting *walk_more_settings(size_t index);
bool walk_the_approver_goes(ctest_t *test, char code);
bool walk_is_a_notice(const char *bytes, size_t length);
void walk_answer_a_notice(void);
bool walk_play(ctest_t *test, const char *story);
void walk_expect_rights(uint16_t flags);

#endif

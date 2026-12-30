#ifndef SYSTEMS_POSTING_SYSTEM_PUB_FOLLOW_STORIES_TESTS_FOLLOW_WORLD_H
#define SYSTEMS_POSTING_SYSTEM_PUB_FOLLOW_STORIES_TESTS_FOLLOW_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { FOLLOW_MESSAGES = 64, FOLLOW_CALLS = 192, FOLLOW_CLOCKS = 3, FOLLOW_CHANNEL = 1, FOLLOW_FIRST_NUMBER = 42, 
       FOLLOW_QUIET_S = 3500, FOLLOW_HEX = 2 * EDITORIAL_ID_BYTES + 1 };

typedef enum follow_approval {
    FOLLOW_NOT_APPROVED = 0,
    FOLLOW_APPROVED,
    FOLLOW_APPROVED_BEFORE_HAND
} follow_approval;

typedef enum follow_rule {
    FOLLOW_RULE_NONE = 0,
    FOLLOW_RULE_ONLINE_TWICE,
    FOLLOW_RULE_UNTOLD_WITHDRAWAL,
    FOLLOW_RULE_UNTOLD_HIDING,
    FOLLOW_RULE_UNTOLD_CHANGE,
    FOLLOW_RULE_SENT_UNAPPROVED,
    FOLLOW_RULE_APPROVED_BUT_OLD,
    FOLLOW_RULE_TOUCHED_FOREIGN,
    FOLLOW_RULE_ASKED_TWICE,
    FOLLOW_RULE_UNTRUE_WORD,
    FOLLOW_RULE_PERSON_OVERWRITTEN,
    FOLLOW_RULE_NEVER_QUIET,
    FOLLOW_RULE_BOOK_DIFFERS,
    FOLLOW_RULE_ASKED_FOR_NOTHING,
    FOLLOW_RULE_NOT_TAKEN_DOWN,
    FOLLOW_RULES
} follow_rule;

typedef enum follow_event {
    FOLLOW_EVENT_REMOVED = 0,
    FOLLOW_EVENT_PUBLISHED = 1,
    FOLLOW_EVENT_CANCELLED = 3,
    FOLLOW_EVENT_HIDDEN = 4
} follow_event;

typedef enum follow_end {
    FOLLOW_END_NONE = 0,
    FOLLOW_END_DONE,
    FOLLOW_END_REFUSED,
    FOLLOW_END_LOST,
    FOLLOW_END_NOT_TAKEN
} follow_end;

typedef struct follow_text {
    uint32_t night;
    uint32_t own;
    uint32_t place;
} follow_text;

typedef struct follow_message {
    follow_text shows;
    uint32_t number;
    uint32_t last_delete;
    uint32_t due_down_since;
    uint8_t is_online;
    uint8_t is_wished_gone;
    uint8_t is_number_typed;
    uint8_t has_vanished;
    uint8_t is_number_known;
} follow_message;

typedef struct follow_call {
    follow_text carries;
    uint64_t go_seq;
    int64_t until_us;
    uint32_t number;
    uint32_t left_at;
    uint16_t operation;
    uint16_t rights;
    follow_end end;
    uint8_t is_out;
    uint8_t is_by_hand;
    uint8_t was_done;
    uint8_t is_settled;
    uint8_t is_wished_gone;
    char pub[FOLLOW_HEX];
} follow_call;

typedef struct follow_world {
    ctest_t *test;
    follow_message messages[FOLLOW_MESSAGES];
    follow_call calls[FOLLOW_CALLS];
    follow_call started;
    follow_text draft;
    follow_text approved;
    uint32_t wake_at_s[FOLLOW_CLOCKS];
    uint32_t last_tick_s[FOLLOW_CLOCKS];
    uint32_t first_clock;
    uint32_t read_to;
    uint32_t message_count;
    uint32_t call_count;
    uint32_t nights;
    uint32_t owns;
    uint32_t place;
    uint32_t declined;
    uint32_t turn;
    uint32_t withdrawn_at;
    follow_event status;
    uint32_t by_hand_at_s;
    uint16_t flags;
    uint8_t has_draft;
    uint8_t has_approval;
    uint8_t is_withdrawn;
    uint8_t is_by_hand;
    uint8_t is_off;
    uint8_t is_told_aloud;
    char post[FOLLOW_HEX];
    follow_rule broken;
    const char *how;
} follow_world;

__attribute__((warn_unused_result)) follow_world *follow_now(void);
void follow_open(ctest_t *test, uint16_t flags);
void follow_set_channel(uint8_t mode, uint16_t flags);
void follow_restart(void);
void follow_wish_down(bool is_by_person);
void follow_take_back(void);
void follow_let_messages_be(void);
void follow_start_clocks(void);
void follow_wait(uint32_t seconds);
void follow_settle(void);
void follow_break(follow_rule rule, const char *how);
void follow_tell(const char *what, uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) const char *follow_rule_name(follow_rule rule);

void follow_hear(void);
void follow_judge_leaving(const follow_call *call);
void follow_judge_rest(void);
void follow_judge_pause(void);
__attribute__((warn_unused_result)) bool follow_is_quiet(void);
__attribute__((warn_unused_result)) follow_message *follow_message_of(uint32_t number);
__attribute__((warn_unused_result)) follow_call *follow_call_out(void);
__attribute__((warn_unused_result)) follow_call *follow_call_of(const char *pub);
void follow_read_request(follow_call *call, const char *bytes, uint32_t length);
__attribute__((warn_unused_result)) follow_text follow_read_text(const char *bytes, uint32_t length);
void follow_lose(follow_call *call, bool was_done);
void follow_answer(follow_call *call, follow_end end, bool was_done);
__attribute__((warn_unused_result)) bool follow_same_text(const follow_text *left, const follow_text *right);

#endif

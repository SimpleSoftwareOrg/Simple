#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_KIT_H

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
    WALK_CHANNEL = 1,
    WALK_LENGTH_S = 7200,
    WALK_FIRST_NUMBER = 42,
    WALK_BY_HAND = 'h',
    WALK_NO_EVENT = 'n'
};

typedef enum walk_status {
    WALK_REMOVED = 0,
    WALK_PUBLISHED = 1,
    WALK_CANCELLED = 3,
    WALK_HIDDEN = 4
} walk_status;

typedef enum walk_method {
    WALK_NO_CALL = 0,
    WALK_SEND = 1,
    WALK_EDIT = 2,
    WALK_DELETE = 3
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
    WALK_RULE_NO_EVENT = 10
} walk_rule;

typedef struct walk_message {
    uint32_t number;
    uint32_t text;
    uint32_t version;
    uint8_t is_online;
    uint8_t is_asked_to_go;
    uint8_t may_go;
    uint8_t is_refused;
} walk_message;

typedef struct walk_call {
    uint32_t number;
    uint32_t text;
    uint32_t version;
    uint8_t method;
    uint8_t is_open;
    uint8_t was_done;
    uint8_t may_go;
    char pub_id[WALK_HEX];
    char reserved[3];
} walk_call;

typedef struct walk_finding {
    uint32_t rule;
    char words[WALK_WORDS];
    char trail[WALK_TRAIL];
} walk_finding;

typedef struct walk_world {
    walk_message messages[WALK_MESSAGES];
    walk_finding findings[WALK_FINDINGS];
    walk_call lost[WALK_LOST];
    walk_call call;
    int64_t start_utc;
    uint32_t message_count;
    uint32_t finding_count;
    uint32_t lost_count;
    uint32_t read_to;
    uint32_t texts;
    uint32_t names;
    uint32_t version;
    uint32_t deletions;
    uint32_t draft_text;
    uint32_t shown_version;
    uint32_t approved_version;
    uint16_t flags;
    uint8_t status;
    uint8_t has_shown;
    uint8_t is_withdrawn;
    uint8_t is_rejected;
    uint8_t is_told;
    uint8_t is_unapproved;
    uint8_t is_approved_late;
    char kind;
    char started[WALK_HEX];
    char trail[WALK_TRAIL];
    char hash[WALK_HASH + 1];
    char shown[WALK_REPLY];
} walk_world;

walk_world *walk_now(void);
void walk_note(uint32_t rule, const char *words, const char *more);
void walk_read_log(void);
void walk_pass(uint32_t seconds);
void walk_run(void);
bool walk_answer_call(ctest_t *test, walk_answer answer);
void walk_lose_the_call(uint8_t was_done);
walk_call *walk_open_loss(const char *pub_id);
uint32_t walk_online(void);
bool walk_event_is_over(void);
int64_t walk_clock(void);
void walk_all_may_go(void);
void walk_delete_by_hand(uint32_t number);
void walk_correct_by_hand(void);

bool walk_post_tool(ctest_t *test, uint16_t tool, const char *more);
uint32_t walk_shown_text(const char *shown);
void walk_judge_words(const char *where, const char *words);
bool walk_act(ctest_t *test, char letter);
bool walk_play(ctest_t *test, const char *story);

#endif

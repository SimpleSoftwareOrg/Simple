#ifndef SYSTEMS_POSTING_EDITORIAL_ALERT_WORDS_ALERT_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_ALERT_WORDS_ALERT_WORDS_H

#include <stdbool.h>
#include <stdint.h>

enum { POSTING_ALERT_STOP_ACTION_BYTES = 80, POSTING_ALERT_STOP_REASON_BYTES = 24 };

enum {
    POSTING_ALERT_DRAFT_WAIT = 1,
    POSTING_ALERT_PUB_WAIT = 2,
    POSTING_ALERT_UNKNOWN_GAVE_UP = 3,
    POSTING_ALERT_CHANNEL_HALTED = 4,
    POSTING_ALERT_REFRESH_FAILED = 5,
    POSTING_ALERT_POST_GONE = 6,
    POSTING_ALERT_REJECTED_AFTER = 7,
    POSTING_ALERT_MANUAL_PACK = 8,
    POSTING_ALERT_DESK_JOB = 9,
    POSTING_ALERT_DESK_STOPPED = 10,
    POSTING_ALERT_PUB_ATTENTION = 11,
    POSTING_ALERT_WEEK_BATCH_INCOMPLETE = 12,
    POSTING_ALERT_POST_MISSED = 13,
    POSTING_ALERT_APPROVAL_LOST = 14,
    POSTING_ALERT_POST_FAILED = 15,
    POSTING_ALERT_LOOK_FAILED = 16,
    POSTING_ALERT_NOT_SEEN = 17,
    POSTING_ALERT_STAFF_BOT = 18,
    POSTING_ALERT_WEEK_CHANGED = 19,
    POSTING_ALERT_MAX = 19,
    POSTING_ALERT_REASON_WEEK_LEFT_OUT = 3
};

enum {
    POSTING_ALERT_REASON_DELETE_REFUSED = 6,
    POSTING_ALERT_REASON_NO_IMAGE = 7,
    POSTING_ALERT_REASON_MANY_IMAGES = 8,
    POSTING_ALERT_REASON_ADDRESS = 9,
    POSTING_ALERT_REASON_EVENT = 10,
    POSTING_ALERT_REASON_EVENT_REMOVED = 11,
    POSTING_ALERT_REASON_EVENT_CANCELLED = 12,
    POSTING_ALERT_REASON_EVENT_HIDDEN = 13,
    POSTING_ALERT_REASON_CHANGE_REFUSED = 14,
    POSTING_ALERT_REASON_PLACE_MOVED = 15,
    POSTING_ALERT_REASON_CANNOT_DELETE = 16,
    POSTING_ALERT_REASON_ATTENTION_MAX = 16
};

enum {
    POSTING_ALERT_SEVERITY_INFO = 1,
    POSTING_ALERT_SEVERITY_PERSON = 2
};

enum {
    POSTING_ALERT_CLOSES_WITH_POST = 1,
    POSTING_ALERT_CLOSES_WITH_PUB = 2,
    POSTING_ALERT_CLOSES_WITH_CHANNEL = 4
};

enum { POSTING_ALERT_DESK_STOP_MAX = 11 };

enum { POSTING_ALERT_REASON_STAFF_NO_KEY = 5, POSTING_ALERT_REASON_STAFF_KEY_WAITS = 32 };

enum {
    POSTING_ALERT_CHANNEL_UNKNOWN_GAVE_UP = 4,
    POSTING_ALERT_CHANNEL_POST_GONE = 5,
    POSTING_ALERT_CHANNEL_REJECTED_AFTER = 6,
    POSTING_ALERT_CHANNEL_LOOK_FAILED = 7,
    POSTING_ALERT_CHANNEL_NOT_SEEN = 8
};

typedef enum posting_alert_step {
    POSTING_ALERT_STEP_NONE = 0,
    POSTING_ALERT_STEP_APPROVE = 1,
    POSTING_ALERT_STEP_CHANNEL_SET = 2,
    POSTING_ALERT_STEP_CLEAR = 3,
    POSTING_ALERT_STEP_COMPLETE_CHALLENGE = 4,
    POSTING_ALERT_STEP_DESK_CLAIM = 5,
    POSTING_ALERT_STEP_EDIT = 6,
    POSTING_ALERT_STEP_FIX_DESK_CONTENT = 7,
    POSTING_ALERT_STEP_MANUAL_POSTED = 8,
    POSTING_ALERT_STEP_REFRESH_AUTH = 9,
    POSTING_ALERT_STEP_REJECT = 10,
    POSTING_ALERT_STEP_RESOLVE = 11,
    POSTING_ALERT_STEP_REVIEW = 12,
    POSTING_ALERT_STEP_ROUTE_IDS_SET = 13,
    POSTING_ALERT_STEP_RULE_SET = 14,
    POSTING_ALERT_STEP_SCHEDULE = 15,
    POSTING_ALERT_STEP_SHOW = 16,
    POSTING_ALERT_STEP_SWITCH_SET = 17,
    POSTING_ALERT_STEP_WITHDRAW = 18,
    POSTING_ALERT_STEP_MANUAL_SKIP = 19,
    POSTING_ALERT_STEP_MAX = 19
} posting_alert_step;

typedef enum posting_alert_tool_kind {
    POSTING_ALERT_TOOL_NONE = 0,
    POSTING_ALERT_TOOL_POSTING = 1,
    POSTING_ALERT_TOOL_OWNER = 2
} posting_alert_tool_kind;

typedef struct posting_alert_tool {
    uint8_t kind;
    uint8_t tool;
    uint8_t reserved[6];
} posting_alert_tool;

typedef struct posting_alert_action {
    const char *name;
    uint8_t arg;
    uint8_t reserved[7];
} posting_alert_action;

__attribute__((warn_unused_result)) const char *posting_alerts_kind_name(uint8_t kind);
__attribute__((warn_unused_result)) uint8_t posting_alerts_severity(uint8_t kind);
__attribute__((warn_unused_result)) bool posting_alerts_ends_with_event(uint8_t kind);
__attribute__((warn_unused_result)) bool posting_alerts_closes_with(uint8_t kind, uint8_t ended);
__attribute__((warn_unused_result)) uint8_t posting_alerts_stop_kind(uint8_t kind);
__attribute__((warn_unused_result)) const char *posting_alerts_reason_text(uint8_t kind, uint8_t reason);
__attribute__((warn_unused_result)) bool posting_alerts_stays_while_online(uint8_t kind, uint8_t reason);
__attribute__((warn_unused_result)) bool posting_alerts_leads_to_text(uint8_t kind, uint8_t reason);
__attribute__((warn_unused_result)) const char *posting_alerts_advice(uint8_t kind);
__attribute__((warn_unused_result)) uint8_t posting_alerts_advice_sends(uint8_t kind);
__attribute__((warn_unused_result)) const char *posting_alerts_stop_action_text(uint8_t reason);
__attribute__((warn_unused_result)) const char *posting_alerts_lost_answer_words(bool is_edit);
__attribute__((warn_unused_result)) const char *posting_alerts_seen_not_found_words(void);
__attribute__((warn_unused_result)) const char *posting_alerts_step_name(posting_alert_step step);
__attribute__((warn_unused_result)) posting_alert_tool posting_alerts_step_tool(posting_alert_step step);
__attribute__((warn_unused_result)) posting_alert_step posting_alerts_step_of(uint8_t kind, uint8_t reason, bool has_post);
__attribute__((warn_unused_result)) bool posting_alerts_ends_by_itself(uint8_t kind, uint8_t reason);
__attribute__((warn_unused_result)) posting_alert_action posting_alerts_action(uint8_t kind, uint8_t reason, bool has_post);

#endif

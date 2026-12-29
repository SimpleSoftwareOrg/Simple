#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_TWO_WEEKS_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_TWO_WEEKS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_kit_type.h"

enum {
    TWO_WEEKS_OWNER = 1,
    TWO_WEEKS_APPROVER = 2,
    TWO_WEEKS_CHANNEL = 1,
    TWO_WEEKS_KEY_TEST = 1,
    TWO_WEEKS_KEY_LIVE = 2,
    TWO_WEEKS_KEY_STAFF = 3,
    TWO_WEEKS_TOOL_COMPOSE = 22,
    TWO_WEEKS_TOOL_RULE = 18,
    TWO_WEEKS_TOOL_SWITCH = 1,
    TWO_WEEKS_STEP_S = 300,
    TWO_WEEKS_MIN_S = 60,
    TWO_WEEKS_HOUR_S = 3600,
    TWO_WEEKS_DAY_S = 86400,
    TWO_WEEKS_DAYS = 14,
    TWO_WEEKS_MISSED_LIMIT_S = 21600,
    TWO_WEEKS_RESTART_MIN = 240,
    TWO_WEEKS_MORNING_MIN = 540,
    TWO_WEEKS_SUN_SETUP_UTC = 1798927200,
    TWO_WEEKS_MON_ONE_UTC = 1799013600,
    TWO_WEEKS_CALLS_MAX = 32,
    TWO_WEEKS_STAFF_MAX = 32,
    TWO_WEEKS_APPROVED_MAX = 32,
    TWO_WEEKS_TELLINGS_MAX = 32,
    TWO_WEEKS_REPLY_MAX = 8192,
    TWO_WEEKS_TEXT_MAX = 256,
    TWO_WEEKS_STAFF_TEXT_MAX = 1024,
    TWO_WEEKS_HASH_MAX = 64,
    TWO_WEEKS_HEX_MAX = 33,
    TWO_WEEKS_CHAT_MAX = 24,
    TWO_WEEKS_KEY_MAX = 32,
    TWO_WEEKS_METHOD_MAX = 24,
    TWO_WEEKS_SELECTORS_MAX = 96
};

typedef enum two_weeks_answer_mode {
    TWO_WEEKS_ANSWER_OK = 0,
    TWO_WEEKS_ANSWER_LOST = 1,
    TWO_WEEKS_ANSWER_PAUSE_40 = 2,
    TWO_WEEKS_ANSWER_NO_KEY = 3,
    TWO_WEEKS_ANSWER_HOLD = 4
} two_weeks_answer_mode;

typedef struct two_weeks_call_rec {
    uint64_t go_seq;
    int64_t utc;
    uint32_t message_id;
    uint8_t is_send;
    uint8_t reserved[3];
    char method[TWO_WEEKS_METHOD_MAX];
    char chat[TWO_WEEKS_CHAT_MAX];
    char key_name[TWO_WEEKS_KEY_MAX];
    char text[TWO_WEEKS_TEXT_MAX];
} two_weeks_call_rec;

typedef struct two_weeks_staff_rec {
    uint64_t go_seq;
    int64_t utc;
    uint8_t is_first;
    uint8_t reserved[7];
    char chat[TWO_WEEKS_CHAT_MAX];
    char key_name[TWO_WEEKS_KEY_MAX];
    char text[TWO_WEEKS_STAFF_TEXT_MAX];
} two_weeks_staff_rec;

typedef struct two_weeks_approved_rec {
    char post_hex[TWO_WEEKS_HEX_MAX];
    char chat[TWO_WEEKS_CHAT_MAX];
    char key_name[TWO_WEEKS_KEY_MAX];
    char text[TWO_WEEKS_TEXT_MAX];
    uint8_t used;
    uint8_t allow_resend;
    uint8_t reserved[6];
} two_weeks_approved_rec;

typedef struct two_weeks_expected_call {
    int64_t utc;
    const char *method;
    const char *chat;
    const char *key_name;
    const char *text;
} two_weeks_expected_call;

typedef struct two_weeks_draft_spec {
    const char *key;
    int64_t start_utc;
    const char *text;
    const char *pic;
} two_weeks_draft_spec;

typedef struct two_weeks_selector_hash {
    uint32_t bytes;
    uint8_t digest[SHA256_BYTES];
    uint8_t reserved[4];
} two_weeks_selector_hash;

typedef struct two_weeks_world {
    posting_bench *bench;
    uint64_t starts;
    uint32_t scan_offset;
    uint32_t call_count;
    uint32_t staff_count;
    uint32_t approved_count;
    uint32_t told_count;
    uint32_t key_change_seq;
    uint32_t next_msg_id;
    uint32_t check_count;
    uint32_t tick_count;
    int64_t now_utc;
    uint8_t answer_mode;
    uint8_t staff_answer_mode;
    uint8_t allow_resend;
    uint8_t check_alerts_once;
    uint8_t has_live_key;
    uint8_t has_test_key;
    uint8_t has_staff_key;
    uint8_t paused_once;
    uint8_t urgent_seen;
    two_weeks_call_rec calls[TWO_WEEKS_CALLS_MAX];
    two_weeks_staff_rec staff_calls[TWO_WEEKS_STAFF_MAX];
    two_weeks_approved_rec approved[TWO_WEEKS_APPROVED_MAX];
    char told_lines[TWO_WEEKS_TELLINGS_MAX][TWO_WEEKS_TEXT_MAX];
    char reply[TWO_WEEKS_REPLY_MAX];
    char waiting_reply[TWO_WEEKS_REPLY_MAX];
    char alerts_reply[TWO_WEEKS_REPLY_MAX];
    char show_reply[TWO_WEEKS_REPLY_MAX];
    char last_post[TWO_WEEKS_HEX_MAX];
    char last_pub[TWO_WEEKS_HEX_MAX];
    two_weeks_selector_hash state_hashes[TWO_WEEKS_SELECTORS_MAX];
} two_weeks_world;

extern const char TWO_WEEKS_TEST_CHAT[];
extern const char TWO_WEEKS_REAL_CHAT[];
extern const char TWO_WEEKS_STAFF_CHAT[];
extern const char TWO_WEEKS_TEST_KEY[];
extern const char TWO_WEEKS_LIVE_KEY[];
extern const char TWO_WEEKS_STAFF_KEY[];
extern const char TWO_WEEKS_IMAGE_BASE[];
extern const char TWO_WEEKS_PIC_ONE[];
extern const char TWO_WEEKS_PIC_TWO[];
extern const char TWO_WEEKS_WEEK_ONE_TEXT[];
extern const char TWO_WEEKS_WEEK_ONE_EDIT[];
extern const char TWO_WEEKS_WEEK_TWO_TEXT[];
extern const char TWO_WEEKS_WEEK_TWO_EDIT[];

__attribute__((warn_unused_result)) two_weeks_world *two_weeks_state(void);
__attribute__((warn_unused_result)) int64_t two_weeks_local_utc(int32_t day_index, int32_t hour, int32_t minute);
void two_weeks_open_sunday(ctest_t *test, bool with_notices);
void two_weeks_set_key(ctest_t *test, uint8_t key_num, uint8_t action);
__attribute__((warn_unused_result)) bool two_weeks_call(ctest_t *test, uint16_t slot, uint16_t tool, const char *args);
__attribute__((warn_unused_result)) bool two_weeks_call_as(ctest_t *test, uint32_t person, uint16_t tool, const char *args);
void two_weeks_make_the_approver_an_owner(ctest_t *test);
__attribute__((warn_unused_result)) bool two_weeks_switch_as(ctest_t *test, uint32_t person, const char *args);
__attribute__((warn_unused_result)) bool two_weeks_compose(ctest_t *test, const two_weeks_draft_spec *spec);
__attribute__((warn_unused_result)) bool two_weeks_show(ctest_t *test, const char *post_hex);
__attribute__((warn_unused_result)) bool two_weeks_approve(ctest_t *test, const char *post_hex, const char *chat, const char *key_name);
__attribute__((warn_unused_result)) bool two_weeks_schedule_utc(ctest_t *test, const char *post_hex, int64_t due_utc);
__attribute__((warn_unused_result)) bool two_weeks_schedule_at(ctest_t *test, const char *post_hex, const char *when_text);
__attribute__((warn_unused_result)) bool two_weeks_edit(ctest_t *test, const char *post_hex, const char *text);
__attribute__((warn_unused_result)) bool two_weeks_withdraw(ctest_t *test, const char *post_hex);
__attribute__((warn_unused_result)) bool two_weeks_resolve(ctest_t *test, const char *pub_hex, const char *outcome, const char *msg_id);
__attribute__((warn_unused_result)) bool two_weeks_switch(ctest_t *test, bool enabled);
__attribute__((warn_unused_result)) bool two_weeks_set_dest(ctest_t *test, const char *chat);
__attribute__((warn_unused_result)) bool two_weeks_set_test_bot(ctest_t *test, bool enabled);
void two_weeks_morning(ctest_t *test, const char *show_post);
void two_weeks_restart(ctest_t *test);
void two_weeks_advance_to(ctest_t *test, int64_t target_utc);
void two_weeks_stall_to(ctest_t *test, int64_t target_utc);
void two_weeks_drain_now(ctest_t *test);
void two_weeks_expect_calls(ctest_t *test, const two_weeks_expected_call *list, uint32_t count);
void two_weeks_check_replay(ctest_t *test, const char *show_post);
__attribute__((warn_unused_result)) bool two_weeks_extract_field(const char *haystack, const char *label, char *out, uint32_t width);
__attribute__((warn_unused_result)) bool two_weeks_find_pub_in_alerts(char out_pub[TWO_WEEKS_HEX_MAX]);
__attribute__((warn_unused_result)) uint32_t two_weeks_count_calls_to(const char *chat);
__attribute__((warn_unused_result)) uint32_t two_weeks_count_staff_with(const char *needle);
void two_weeks_copy_text(char *dst, uint32_t cap, core_str_t src);
void two_weeks_handle_outcall(ctest_t *test, const void *raw_rec);
void two_weeks_accept_declare(ctest_t *test, const void *raw_rec);
__attribute__((warn_unused_result)) unsigned char *two_weeks_wire_buf(uint32_t *cap_out);
void two_weeks_check_invariants(ctest_t *test);

#endif

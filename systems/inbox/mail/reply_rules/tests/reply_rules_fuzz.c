#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/reply_rules/reply_rules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint8_t reply_rules_fuzz_byte(const uint8_t *data, size_t size, size_t offset) {
    if (offset >= size) return 0;
    return data[offset];
}

static uint32_t reply_rules_fuzz_word(const uint8_t *data, size_t size, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4; index++) {
        value = (value << 8U) | reply_rules_fuzz_byte(data, size, offset + index);
    }
    return value;
}

static int64_t reply_rules_fuzz_i64(const uint8_t *data, size_t size, size_t offset) {
    uint64_t bits = 0;
    int64_t value = 0;
    for (size_t index = 0; index < 8; index++) {
        bits = (bits << 8U) | reply_rules_fuzz_byte(data, size, offset + index);
    }
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void reply_rules_fuzz_fill(void *target, size_t target_size, const uint8_t *data, size_t size) {
    uint8_t *bytes = target;
    size_t copy = size > target_size ? target_size : size;
    memset(bytes, 0, target_size);
    if (copy > 0) memcpy(bytes, data, copy);
}

static void reply_rules_fuzz_validators(const uint8_t *data, size_t size) {
    uint8_t first = reply_rules_fuzz_byte(data, size, 0);
    uint8_t second = reply_rules_fuzz_byte(data, size, 1);
    uint32_t person = reply_rules_fuzz_word(data, size, 2);
    uint16_t days = (uint16_t)reply_rules_fuzz_word(data, size, 6);
    (void)mail_reply_all_zero(data, size);
    (void)mail_reply_valid_channel(first);
    (void)mail_reply_valid_author(first, person);
    (void)mail_reply_valid_retention(days);
    (void)mail_reply_is_open_state(first);
    (void)mail_reply_is_closed_state(first);
    (void)mail_replies_can_move(first, second);
    (void)mail_replies_reason_text(first);
}

static void reply_rules_fuzz_handler_fields(const uint8_t *data, size_t size) {
    static mail_reply_draft draft;
    static mail_reply_edit edit;
    static mail_reply_rewrite rewrite;
    static mail_reply_approve approve;
    static mail_reply_withdraw withdraw;
    static mail_reply_resolve_unknown resolve;
    static mail_answer_window_set window_set;
    static mail_reply_sent sent;
    reply_rules_fuzz_fill(&draft, sizeof draft, data, size);
    reply_rules_fuzz_fill(&edit, sizeof edit, data, size);
    reply_rules_fuzz_fill(&rewrite, sizeof rewrite, data, size);
    reply_rules_fuzz_fill(&approve, sizeof approve, data, size);
    reply_rules_fuzz_fill(&withdraw, sizeof withdraw, data, size);
    reply_rules_fuzz_fill(&resolve, sizeof resolve, data, size);
    reply_rules_fuzz_fill(&window_set, sizeof window_set, data, size);
    reply_rules_fuzz_fill(&sent, sizeof sent, data, size);
    (void)mail_reply_check_draft_fields(&draft);
    (void)mail_reply_check_edit_fields(&edit);
    (void)mail_reply_check_rewrite_fields(&rewrite);
    (void)mail_reply_check_approve_fields(&approve);
    (void)mail_reply_check_withdraw_fields(&withdraw);
    (void)mail_reply_check_resolve_fields(&resolve);
    (void)mail_reply_check_window_set_fields(&window_set);
    (void)mail_reply_check_sent_fields(&sent);
}

static void reply_rules_fuzz_fold_fields_one(const uint8_t *data, size_t size) {
    static mail_receive_message receive;
    static mail_reply_drafted drafted;
    static mail_reply_revised revised;
    uint32_t revision = reply_rules_fuzz_word(data, size, 0);
    uint8_t existing = reply_rules_fuzz_byte(data, size, 4);
    uint8_t disclosure = reply_rules_fuzz_byte(data, size, 5);
    uint8_t version = reply_rules_fuzz_byte(data, size, 6);
    reply_rules_fuzz_fill(&receive, sizeof receive, data, size);
    reply_rules_fuzz_fill(&drafted, sizeof drafted, data, size);
    reply_rules_fuzz_fill(&revised, sizeof revised, data, size);
    (void)mail_reply_valid_receive_fields(&receive);
    (void)mail_reply_valid_drafted_fields(&drafted);
    (void)mail_reply_valid_revised_fields(&revised, revision);
    (void)mail_reply_next_disclosure_version(existing, disclosure, version);
}

static void reply_rules_fuzz_fold_fields_two(const uint8_t *data, size_t size) {
    static mail_reply_approved approved;
    static mail_reply_approve approve;
    uint8_t state = reply_rules_fuzz_byte(data, size, 0);
    uint8_t swept = reply_rules_fuzz_byte(data, size, 1);
    uint8_t disclosure = reply_rules_fuzz_byte(data, size, 2);
    uint8_t model_drafted = reply_rules_fuzz_byte(data, size, 3);
    uint32_t revision = reply_rules_fuzz_word(data, size, 4);
    reply_rules_fuzz_fill(&approved, sizeof approved, data, size);
    reply_rules_fuzz_fill(&approve, sizeof approve, data, size);
    (void)mail_reply_check_editable_fields(state, swept, revision);
    (void)mail_reply_check_approve_slot_fields(state, swept, disclosure, model_drafted);
    (void)mail_reply_approve_matches(&approve, approved.approved_hash, revision);
    (void)mail_reply_valid_approved_fields(&approved, approve.expected_hash, revision, disclosure);
}

static void reply_rules_fuzz_ids(const uint8_t *data, size_t size) {
    uint8_t first[32];
    uint8_t second[32];
    uint8_t output[16];
    uint8_t channel = reply_rules_fuzz_byte(data, size, 64);
    reply_rules_fuzz_fill(first, sizeof first, data, size);
    reply_rules_fuzz_fill(second, sizeof second, data, size);
    (void)mail_replies_derive_id(first, first + 16, output);
    (void)mail_reply_derive_msg_id(channel, first, second, output);
    (void)mail_reply_derive_thread_id(channel, first, output);
    (void)mail_replies_derive_id(NULL, first + 16, output);
    (void)mail_replies_derive_id(first, first + 16, NULL);
    (void)mail_reply_derive_msg_id(channel, NULL, second, output);
    (void)mail_reply_derive_msg_id(channel, first, second, NULL);
    (void)mail_reply_derive_thread_id(channel, NULL, output);
    (void)mail_reply_derive_thread_id(channel, first, NULL);
}

static void reply_rules_fuzz_time(const uint8_t *data, size_t size) {
    int64_t first = reply_rules_fuzz_i64(data, size, 0);
    int64_t second = reply_rules_fuzz_i64(data, size, 8);
    int64_t third = reply_rules_fuzz_i64(data, size, 16);
    int64_t closes = 0;
    uint32_t counter = reply_rules_fuzz_word(data, size, 24);
    (void)mail_reply_time_seconds(first);
    (void)mail_reply_add_days_sat(second, (uint16_t)reply_rules_fuzz_word(data, size, 28));
    (void)mail_reply_add_window_sat(third, reply_rules_fuzz_word(data, size, 32));
    (void)mail_reply_pick_closed_window(first, second, third, &closes);
    (void)mail_reply_pick_closed_window(first, second, third, NULL);
    (void)mail_reply_pick_effective_close(second, third, &closes);
    (void)mail_reply_pick_effective_close(second, third, NULL);
    mail_reply_bump_counter(&counter);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reply_rules_fuzz_validators(data, size);
    reply_rules_fuzz_handler_fields(data, size);
    reply_rules_fuzz_fold_fields_one(data, size);
    reply_rules_fuzz_fold_fields_two(data, size);
    reply_rules_fuzz_ids(data, size);
    reply_rules_fuzz_time(data, size);
    return 0;
}

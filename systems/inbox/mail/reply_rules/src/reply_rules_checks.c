#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/reply_rules/reply_rules.h"

uint8_t mail_reply_check_draft_fields(const mail_reply_draft *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->thread_id, MAIL_ID_BYTES)) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    if (mail_reply_all_zero(event->nonce, MAIL_ID_BYTES)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->author_kind != MAIL_AUTHOR_PERSON && event->author_kind != MAIL_AUTHOR_MODEL) {
        return MAIL_REPLY_REJECT_BAD_AUTHOR;
    }
    if (!mail_reply_valid_author(event->author_kind, event->person)) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    return 0;
}

uint8_t mail_reply_check_edit_fields(const mail_reply_edit *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    if (event->author_kind != MAIL_AUTHOR_PERSON && event->author_kind != MAIL_AUTHOR_MODEL) {
        return MAIL_REPLY_REJECT_BAD_AUTHOR;
    }
    if (!mail_reply_valid_author(event->author_kind, event->person)) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    return 0;
}

uint8_t mail_reply_check_rewrite_fields(const mail_reply_rewrite *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    return 0;
}

uint8_t mail_reply_check_approve_fields(const mail_reply_approve *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (event->revision == 0) return MAIL_REPLY_REJECT_BAD_INPUT;
    return 0;
}

uint8_t mail_reply_check_withdraw_fields(const mail_reply_withdraw *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    return 0;
}

uint8_t mail_reply_check_resolve_fields(const mail_reply_resolve_unknown *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (event->resolution != MAIL_RESOLVE_SENT && event->resolution != MAIL_RESOLVE_NOT_SENT) {
        return MAIL_REPLY_REJECT_BAD_INPUT;
    }
    return 0;
}

uint8_t mail_reply_check_window_set_fields(const mail_answer_window_set *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (!mail_reply_valid_channel(event->channel)) return MAIL_REPLY_REJECT_BAD_CHANNEL;
    if (event->window_s > MAIL_ANSWER_WINDOW_MAX_S) return MAIL_REPLY_REJECT_BAD_WINDOW;
    return 0;
}

uint8_t mail_reply_check_sent_fields(const mail_reply_sent *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->far_id_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    return 0;
}

uint8_t mail_reply_next_disclosure_version(uint8_t existing, uint8_t disclosure, uint8_t version) {
    if (disclosure == 0U) return 0U;
    return existing != 0U ? existing : version;
}

bool mail_reply_valid_receive_fields(const mail_receive_message *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX || !mail_reply_valid_channel(event->channel)) return false;
    if (mail_reply_all_zero(event->ext_id_hash, MAIL_HASH_BYTES) || mail_reply_all_zero(event->thread_key_hash, MAIL_HASH_BYTES)) return false;
    return !mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES) && !mail_reply_all_zero(event->sender_hash, MAIL_HASH_BYTES);
}

bool mail_reply_valid_drafted_fields(const mail_reply_drafted *event) {
    uint8_t expect_disc = event->author_kind == MAIL_AUTHOR_MODEL ? 1 : 0;
    if (!mail_reply_valid_channel(event->channel) || !mail_reply_valid_author(event->author_kind, event->person)) return false;
    if (event->disclosure != expect_disc || event->text_bytes > MAIL_TEXT_BYTES_MAX) return false;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (mail_reply_all_zero(event->reply_id, MAIL_ID_BYTES) || mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return false;
    return true;
}

uint8_t mail_reply_check_editable_fields(uint8_t state, uint8_t swept, uint32_t revision) {
    if (swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(state, MAIL_REPLY_STATE_DRAFTED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (revision == UINT32_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    return 0;
}

uint8_t mail_reply_check_approve_slot_fields(uint8_t state, uint8_t swept, uint8_t disclosure, uint8_t model_drafted) {
    if (swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (disclosure != model_drafted) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(state, MAIL_REPLY_STATE_APPROVED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    return 0;
}

bool mail_reply_approve_matches(const mail_reply_approve *event, const uint8_t text_hash[MAIL_HASH_BYTES],
                                uint32_t revision) {
    if (event->revision != revision) return false;
    return memcmp(event->expected_hash, text_hash, MAIL_HASH_BYTES) == 0;
}

bool mail_reply_valid_revised_fields(const mail_reply_revised *event, uint32_t revision) {
    if (!mail_reply_valid_author(event->author_kind, event->person)) return false;
    if (event->revision <= revision || event->text_bytes > MAIL_TEXT_BYTES_MAX) return false;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return false;
    return mail_reply_all_zero(event->reserved, sizeof event->reserved);
}

bool mail_reply_valid_approved_fields(const mail_reply_approved *event, const uint8_t text_hash[MAIL_HASH_BYTES],
                                      uint32_t revision, uint8_t disclosure) {
    if (event->person == 0 || event->revision != revision || event->disclosure != disclosure) return false;
    if (memcmp(event->approved_hash, text_hash, MAIL_HASH_BYTES) != 0) return false;
    return mail_reply_all_zero(event->reserved, sizeof event->reserved);
}

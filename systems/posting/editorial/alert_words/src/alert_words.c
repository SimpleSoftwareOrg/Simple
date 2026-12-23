#include <stddef.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

static const char *const KIND_NAMES[POSTING_ALERT_MAX + 1] = {
    "none", "draft_wait", "pub_wait", "unknown_gave_up", "channel_halted", "refresh_failed",
    "post_gone", "rejected_after", "manual_pack", "desk_job", "desk_stopped", "pub_attention",
    "week_batch_incomplete", "post_missed", "approval_lost", "post_failed"
};

static const char *const FIXED_REASONS[POSTING_ALERT_MAX + 1] = {
    "unknown", "awaiting approval", "unknown unresolved", "unknown outcome gave up", "channel halted",
    "refresh failed", "post gone", "rejected after live", "manual pack to post", "desk job queued",
    "desk run stopped", "publication needs attention", "week batch released incomplete", "it was too late to send it",
    "a planned post lost its approval", "a planned post was not sent"
};

static const char *const STOP_ACTIONS[12] = {
    "none", "Fix the playbook or its content.", "Wait for the console lock to be released.",
    "Fix the precondition and clear the stop.", "Sign in at the console.",
    "Clear the challenge or consent prompt at the console and clear the stop.",
    "Check the control at the console and clear the stop.",
    "Inspect the unexpected screen or popup at the console and clear the stop.",
    "Fix the preview and clear the stop.", "Check the submit gate and clear the stop.",
    "Check the screen at the console and clear the stop.",
    "Check the guest and network, then clear the stop."
};

static const char *const WAIT_REASONS[6] = {
    "none", "manual channel", "unknown unresolved", "login or challenge", "auth failed", "desk content"
};

static const char *const ATTENTION_REASONS[POSTING_ALERT_REASON_EVENT_HIDDEN + 1] = {
    "none", "old post remains live; remove it by hand", "old post remains live; remove it by hand",
    "old post remains live; remove it by hand", "old post remains live; remove it by hand",
    "old post remains live; remove it by hand", "old post remains live; automatic removal failed; remove by hand",
    "story has no image", "story has many images",
    "the address behind the button of a live post changed; edit and approve it",
    "the event of a live post changed",
    "the event was removed from the calendar; its post is still online",
    "the event was cancelled; its post is still online",
    "the event is hidden in the calendar; its post is still online"
};

static const char *const DESK_STOP_REASONS[12] = {
    "none", "playbook stop", "console locked", "precondition failed", "sign-in needed",
    "blocker or popup", "control stop", "unexpected screen", "preview differs",
    "submit gate closed", "model bad reply", "io failure"
};

static const char *const DEFAULT_ACTIONS[POSTING_ALERT_MAX + 1] = {
    "review", "approve", "resolve_unknown", "resolve_unknown", "switch_set", "refresh_auth",
    "withdraw", "withdraw", "manual_posted", "desk_claim", "clear", "withdraw", "review", "schedule", "show", "edit"
};

static const uint8_t DEFAULT_ARGS[POSTING_ALERT_MAX + 1] = {
    POSTING_ALERT_ARG_PUB, POSTING_ALERT_ARG_POST, POSTING_ALERT_ARG_PUB, POSTING_ALERT_ARG_PUB,
    POSTING_ALERT_ARG_CHANNEL, POSTING_ALERT_ARG_CHANNEL, POSTING_ALERT_ARG_POST, POSTING_ALERT_ARG_POST,
    POSTING_ALERT_ARG_PUB, POSTING_ALERT_ARG_JOB, POSTING_ALERT_ARG_SITE, POSTING_ALERT_ARG_POST,
    POSTING_ALERT_ARG_NONE, POSTING_ALERT_ARG_POST, POSTING_ALERT_ARG_POST, POSTING_ALERT_ARG_POST
};

static const char *const WAIT_ACTION_NAMES[6] = {
    "review", "manual_posted", "resolve_unknown", "complete_challenge", "refresh_auth", "fix_desk_content"
};

const char *posting_alerts_stop_action_text(uint8_t reason) {
    if (reason == 0 || reason > POSTING_ALERT_DESK_STOP_MAX) return STOP_ACTIONS[0];
    return STOP_ACTIONS[reason];
}

const char *posting_alerts_kind_name(uint8_t kind) {
    if (kind == 0 || kind > POSTING_ALERT_MAX) return "unknown";
    return KIND_NAMES[kind];
}

uint8_t posting_alerts_stop_kind(uint8_t kind) {
    return kind == POSTING_ALERT_REFRESH_FAILED ? POSTING_ALERT_CHANNEL_HALTED : kind;
}

static const char *channel_reason_text(uint8_t reason) {
    if (reason <= POSTING_HALT_REPEATED_FAILURE) return posting_halt_word(reason, 0u);
    if (reason == POSTING_ALERT_CHANNEL_UNKNOWN_GAVE_UP) return "unknown outcome gave up";
    if (reason == POSTING_ALERT_CHANNEL_POST_GONE) return "post gone";
    if (reason == POSTING_ALERT_CHANNEL_REJECTED_AFTER) return "rejected after live";
    return "unknown";
}

static const char *ranged_reason(uint8_t reason, const char *const *table, uint8_t limit, const char *fallback) {
    return reason <= limit ? table[reason] : fallback;
}

const char *posting_alerts_reason_text(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_PUB_WAIT) return ranged_reason(reason, WAIT_REASONS, 5u, "unknown");
    if (kind == POSTING_ALERT_CHANNEL_HALTED) return channel_reason_text(reason);
    if (kind == POSTING_ALERT_REFRESH_FAILED) return posting_renew_word(reason);
    if (kind == POSTING_ALERT_PUB_ATTENTION) return ranged_reason(reason, ATTENTION_REASONS, POSTING_ALERT_REASON_EVENT_HIDDEN, "unknown");
    if (kind == POSTING_ALERT_DESK_STOPPED) return ranged_reason(reason, DESK_STOP_REASONS, 11u, "unknown");
    if (kind == 0 || kind > POSTING_ALERT_MAX) return "unknown";
    return FIXED_REASONS[kind];
}

const char *posting_alerts_advice(uint8_t kind) {
    if (kind == POSTING_ALERT_POST_MISSED) return "schedule it again with at=now or a new time, or withdraw it";
    return NULL;
}

static void wait_action(posting_alert_action *action, uint8_t reason) {
    action->name = reason <= 5u ? WAIT_ACTION_NAMES[reason] : "review";
    action->arg = POSTING_ALERT_ARG_PUB;
}

static bool post_target_kind(uint8_t kind) {
    return kind == POSTING_ALERT_POST_GONE || kind == POSTING_ALERT_REJECTED_AFTER ||
           kind == POSTING_ALERT_PUB_ATTENTION;
}

static const char *changed_action(uint8_t reason) {
    if (reason == POSTING_ALERT_REASON_ADDRESS) return "edit";
    return reason == POSTING_ALERT_REASON_EVENT ? "show" : DEFAULT_ACTIONS[POSTING_ALERT_PUB_ATTENTION];
}

posting_alert_action posting_alerts_action(uint8_t kind, uint8_t reason, bool has_post) {
    posting_alert_action action = {.name = "review", .arg = POSTING_ALERT_ARG_PUB};
    if (kind == POSTING_ALERT_PUB_WAIT) {
        wait_action(&action, reason);
    } else if (post_target_kind(kind) && !has_post) {
        action.name = "review";
        action.arg = POSTING_ALERT_ARG_PUB;
    } else if (kind > 0 && kind <= POSTING_ALERT_MAX) {
        action.name = kind == POSTING_ALERT_PUB_ATTENTION ? changed_action(reason) : DEFAULT_ACTIONS[kind];
        action.arg = DEFAULT_ARGS[kind];
    }
    return action;
}

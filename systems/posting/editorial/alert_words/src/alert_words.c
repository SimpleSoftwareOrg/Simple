#include <stddef.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

typedef struct alert_kind {
    const char *name;
    const char *reason;
    const char *action;
    const char *advice;
    uint8_t arg;
    uint8_t severity;
    uint8_t closes;
    uint8_t reserved[5];
} alert_kind;

static const alert_kind KINDS[POSTING_ALERT_MAX + 1] = {
    [POSTING_ALERT_DRAFT_WAIT] = {.name = "draft_wait", .reason = "awaiting approval",
        .action = "approve", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_PUB_WAIT] = {.name = "pub_wait", .reason = "unknown unresolved",
        .action = "resolve", .arg = POSTING_ALERT_ARG_PUB, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_UNKNOWN_GAVE_UP] = {.name = "unknown_gave_up",
        .reason = "the channel's answer to a deletion was lost",
        .advice = "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online",
        .action = "resolve", .arg = POSTING_ALERT_ARG_PUB, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_CHANNEL_HALTED] = {.name = "channel_halted", .reason = "channel halted",
        .action = "switch_set", .arg = POSTING_ALERT_ARG_CHANNEL, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_CHANNEL},
    [POSTING_ALERT_REFRESH_FAILED] = {.name = "refresh_failed", .reason = "refresh failed",
        .action = "refresh_auth", .arg = POSTING_ALERT_ARG_CHANNEL, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_CHANNEL},
    [POSTING_ALERT_POST_GONE] = {.name = "post_gone", .reason = "post gone",
        .action = "show", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_REJECTED_AFTER] = {.name = "rejected_after", .reason = "the channel rejected the post after it had taken it",
        .action = "show", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_MANUAL_PACK] = {.name = "manual_pack", .reason = "manual pack to post",
        .action = "manual_posted", .arg = POSTING_ALERT_ARG_PUB, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_DESK_JOB] = {.name = "desk_job", .reason = "desk job queued",
        .action = "desk_claim", .arg = POSTING_ALERT_ARG_JOB, .severity = POSTING_ALERT_SEVERITY_INFO},
    [POSTING_ALERT_DESK_STOPPED] = {.name = "desk_stopped", .reason = "desk run stopped",
        .action = "clear", .arg = POSTING_ALERT_ARG_SITE, .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_PUB_ATTENTION] = {.name = "pub_attention", .reason = "publication needs attention",
        .action = "withdraw", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_WEEK_BATCH_INCOMPLETE] = {.name = "week_batch_incomplete", .reason = "week batch released incomplete",
        .action = "review", .arg = POSTING_ALERT_ARG_NONE, .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_POST_MISSED] = {.name = "post_missed", .reason = "it was too late to send it",
        .action = "schedule", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST,
        .advice = "schedule it again with at=now or a new time, or withdraw it"},
    [POSTING_ALERT_APPROVAL_LOST] = {.name = "approval_lost", .reason = "a planned post lost its approval",
        .action = "show", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_POST_FAILED] = {.name = "post_failed", .reason = "a planned post was not sent",
        .action = "edit", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_LOOK_FAILED] = {.name = "look_failed",
        .reason = "for about a day no live post of this channel could be looked at",
        .advice = "look yourself whether the posts are online and check the key of the channel, then switch the channel on again; "
                  "a look that finds a post closes this alert too",
        .action = "switch_set", .arg = POSTING_ALERT_ARG_CHANNEL, .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_NOT_SEEN] = {.name = "not_seen",
        .reason = "the channel took the post, but no look has seen it online yet",
        .advice = "look at the channel: if the post is online, there is nothing to do; if it is not, withdraw it and post it by hand",
        .action = "show", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_STAFF_BOT] = {.name = "staff_bot",
        .reason = "the staff bot is switched off: its last message did not surely reach your private staff group",
        .advice = "an owner calls rule_set with kind=notices to see why, repairs it and sets enabled=true again",
        .action = "rule_set", .arg = POSTING_ALERT_ARG_NONE, .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_WEEK_CHANGED] = {.name = "week_changed",
        .reason = "an event of the week this post is about changed since its text was written",
        .advice = "read the post: if its text is now wrong, call edit, then approve",
        .action = "show", .arg = POSTING_ALERT_ARG_POST, .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST}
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

static const char LOST_ANSWER_POST[] = "the channel's answer was lost; the post may be online";
static const char LOST_ANSWER_EDIT[] = "the channel's answer was lost; the old text is online, the new one may be";
static const char SEEN_NOT_FOUND[] = "the channel does not find this message, but a person saw it: look there";

static const char *const WAIT_REASONS[6] = {
    "none", "manual channel", LOST_ANSWER_POST, "login or challenge", "auth failed", "desk content"
};

const char *posting_alerts_lost_answer_words(bool is_edit) {
    return is_edit ? LOST_ANSWER_EDIT : LOST_ANSWER_POST;
}

const char *posting_alerts_seen_not_found_words(void) {
    return SEEN_NOT_FOUND;
}

static const char *const ATTENTION_REASONS[POSTING_ALERT_REASON_ATTENTION_MAX + 1] = {
    "none", "old post remains live; remove it by hand", "old post remains live; remove it by hand",
    "old post remains live; remove it by hand", "old post remains live; remove it by hand",
    "old post remains live; remove it by hand", "still online, to be deleted there by hand: the channel refused to delete it",
    "story has no image", "story has many images",
    "the address behind the button of a live post changed; edit and approve it",
    "the event of a live post changed",
    "the event was removed from the calendar; its post is still online",
    "the event was cancelled; its post is still online",
    "the event is hidden in the calendar; its post is still online",
    "the channel refused to change it: the old text is still online, unless the message is gone",
    "still online, to be deleted there by hand: this channel has another destination since it went out",
    "still online: Simple has deleted nothing, delete it there by hand; this channel can no longer delete"
};

static const char *const DESK_STOP_REASONS[12] = {
    "none", "playbook stop", "console locked", "precondition failed", "sign-in needed",
    "blocker or popup", "control stop", "unexpected screen", "preview differs",
    "submit gate closed", "model bad reply", "io failure"
};

static const char *const WAIT_ACTION_NAMES[6] = {
    "review", "manual_posted", "resolve", "complete_challenge", "refresh_auth", "fix_desk_content"
};

const char *posting_alerts_stop_action_text(uint8_t reason) {
    if (reason == 0 || reason > POSTING_ALERT_DESK_STOP_MAX) return STOP_ACTIONS[0];
    return STOP_ACTIONS[reason];
}

const char *posting_alerts_kind_name(uint8_t kind) {
    if (kind == 0 || kind > POSTING_ALERT_MAX) return "unknown";
    return KINDS[kind].name;
}

uint8_t posting_alerts_severity(uint8_t kind) {
    if (kind == 0 || kind > POSTING_ALERT_MAX) return 0;
    return KINDS[kind].severity;
}

bool posting_alerts_ends_with_event(uint8_t kind) {
    return kind == POSTING_ALERT_DRAFT_WAIT || kind == POSTING_ALERT_POST_MISSED ||
           kind == POSTING_ALERT_APPROVAL_LOST || kind == POSTING_ALERT_POST_FAILED || kind == POSTING_ALERT_NOT_SEEN;
}

bool posting_alerts_closes_with(uint8_t kind, uint8_t ended) {
    if (kind == 0 || kind > POSTING_ALERT_MAX) return false;
    return (KINDS[kind].closes & ended) != 0;
}

uint8_t posting_alerts_stop_kind(uint8_t kind) {
    return kind == POSTING_ALERT_REFRESH_FAILED ? POSTING_ALERT_CHANNEL_HALTED : kind;
}

static const char *channel_reason_text(uint8_t reason) {
    if (reason <= POSTING_HALT_REPEATED_FAILURE) return posting_halt_word(reason, 0u);
    if (reason == POSTING_ALERT_CHANNEL_UNKNOWN_GAVE_UP) return "unknown outcome gave up";
    if (reason == POSTING_ALERT_CHANNEL_POST_GONE) return "post gone";
    if (reason == POSTING_ALERT_CHANNEL_REJECTED_AFTER) return "the channel rejected the post after it had taken it";
    return "unknown";
}

static const char *ranged_reason(uint8_t reason, const char *const *table, uint8_t limit, const char *fallback) {
    return reason <= limit ? table[reason] : fallback;
}

static const char STAFF_NO_KEY[] = "the staff bot is switched off: its key is missing on the server, or it is the key of the bot that posts; "
                                   "the staff group needs a bot of its own";

const char *posting_alerts_reason_text(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_PUB_WAIT) return ranged_reason(reason, WAIT_REASONS, 5u, "unknown");
    if (kind == POSTING_ALERT_CHANNEL_HALTED) return channel_reason_text(reason);
    if (kind == POSTING_ALERT_REFRESH_FAILED) return posting_renew_word(reason);
    if (kind == POSTING_ALERT_PUB_ATTENTION) return ranged_reason(reason, ATTENTION_REASONS, POSTING_ALERT_REASON_ATTENTION_MAX, "unknown");
    if (kind == POSTING_ALERT_DESK_STOPPED) return ranged_reason(reason, DESK_STOP_REASONS, 11u, "unknown");
    if (kind == POSTING_ALERT_STAFF_BOT && reason == POSTING_ALERT_REASON_STAFF_NO_KEY) return STAFF_NO_KEY;
    if (kind == 0 || kind > POSTING_ALERT_MAX) return "unknown";
    return KINDS[kind].reason;
}

bool posting_alerts_stays_while_online(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_UNKNOWN_GAVE_UP) return true;
    return kind == POSTING_ALERT_PUB_ATTENTION && reason != POSTING_ALERT_REASON_NO_IMAGE && reason != POSTING_ALERT_REASON_MANY_IMAGES;
}

bool posting_alerts_leads_to_text(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_PUB_ATTENTION) return reason == POSTING_ALERT_REASON_ADDRESS || reason == POSTING_ALERT_REASON_EVENT;
    return kind == POSTING_ALERT_DRAFT_WAIT || kind == POSTING_ALERT_POST_MISSED || kind == POSTING_ALERT_APPROVAL_LOST ||
           kind == POSTING_ALERT_POST_FAILED;
}

const char *posting_alerts_advice(uint8_t kind) {
    if (kind == POSTING_ALERT_POST_GONE) return need_words_do(NEED_WORDS_GONE);
    if (kind == POSTING_ALERT_REJECTED_AFTER) return need_words_do(NEED_WORDS_REJECTED);
    return kind <= POSTING_ALERT_MAX ? KINDS[kind].advice : NULL;
}

static void wait_action(posting_alert_action *action, uint8_t reason) {
    action->name = reason <= 5u ? WAIT_ACTION_NAMES[reason] : "review";
    action->arg = POSTING_ALERT_ARG_PUB;
}

static bool post_target_kind(uint8_t kind) {
    return kind == POSTING_ALERT_UNKNOWN_GAVE_UP || kind == POSTING_ALERT_POST_GONE || kind == POSTING_ALERT_REJECTED_AFTER ||
           kind == POSTING_ALERT_PUB_ATTENTION || kind == POSTING_ALERT_NOT_SEEN;
}

static const char *changed_action(uint8_t reason) {
    if (reason == POSTING_ALERT_REASON_ADDRESS) return "edit";
    return reason == POSTING_ALERT_REASON_EVENT ? "show" : KINDS[POSTING_ALERT_PUB_ATTENTION].action;
}

posting_alert_action posting_alerts_action(uint8_t kind, uint8_t reason, bool has_post) {
    posting_alert_action action = {.name = "review", .arg = POSTING_ALERT_ARG_PUB};
    if (kind == POSTING_ALERT_PUB_WAIT) {
        wait_action(&action, reason);
    } else if (post_target_kind(kind) && !has_post) {
        action.name = "review";
        action.arg = POSTING_ALERT_ARG_PUB;
    } else if (kind > 0 && kind <= POSTING_ALERT_MAX) {
        action.name = kind == POSTING_ALERT_PUB_ATTENTION ? changed_action(reason) : KINDS[kind].action;
        action.arg = KINDS[kind].arg;
    }
    return action;
}

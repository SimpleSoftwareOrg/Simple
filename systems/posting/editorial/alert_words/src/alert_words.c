#include <stddef.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

typedef struct alert_step_info {
    const char *name;
    uint8_t tool_kind;
    uint8_t tool;
    uint8_t reserved[6];
} alert_step_info;

typedef struct alert_kind {
    const char *name;
    const char *reason;
    const char *advice;
    uint8_t sends;
    uint8_t step;
    uint8_t arg;
    uint8_t severity;
    uint8_t closes;
    uint8_t reserved[4];
} alert_kind;

static const alert_step_info STEP_INFO[POSTING_ALERT_STEP_MAX + 1] = {
    [POSTING_ALERT_STEP_NONE] = {"none", POSTING_ALERT_TOOL_NONE, 0u, {0}},
    [POSTING_ALERT_STEP_APPROVE] = {"approve", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_APPROVE, {0}},
    [POSTING_ALERT_STEP_CHANNEL_SET] = {"channel_set", POSTING_ALERT_TOOL_OWNER, 0u, {0}},
    [POSTING_ALERT_STEP_CLEAR] = {"clear", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_CLEAR, {0}},
    [POSTING_ALERT_STEP_COMPLETE_CHALLENGE] = {"complete_challenge", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_DESK_CLAIM] = {"desk_claim", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_EDIT] = {"edit", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_FIX_DESK_CONTENT] = {"fix_desk_content", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_MANUAL_POSTED] = {"manual_posted", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_REFRESH_AUTH] = {"refresh_auth", POSTING_ALERT_TOOL_OWNER, 0u, {0}},
    [POSTING_ALERT_STEP_REJECT] = {"reject", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_REJECT, {0}},
    [POSTING_ALERT_STEP_RESOLVE] = {"resolve", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_RESOLVE, {0}},
    [POSTING_ALERT_STEP_REVIEW] = {"review", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_ROUTE_IDS_SET] = {"route_ids_set", POSTING_ALERT_TOOL_OWNER, 0u, {0}},
    [POSTING_ALERT_STEP_RULE_SET] = {"rule_set", POSTING_ALERT_TOOL_OWNER, 0u, {0}},
    [POSTING_ALERT_STEP_SCHEDULE] = {"schedule", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_SCHEDULE, {0}},
    [POSTING_ALERT_STEP_SHOW] = {"show", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
    [POSTING_ALERT_STEP_SWITCH_SET] = {"switch_set", POSTING_ALERT_TOOL_OWNER, 0u, {0}},
    [POSTING_ALERT_STEP_WITHDRAW] = {"withdraw", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_WITHDRAW, {0}},
    [POSTING_ALERT_STEP_MANUAL_SKIP] = {"manual_skip", POSTING_ALERT_TOOL_POSTING, POSTING_TOOL_EDIT, {0}},
};

static const alert_kind KINDS[POSTING_ALERT_MAX + 1] = {
    [POSTING_ALERT_DRAFT_WAIT] = {.name = "draft_wait", .reason = "awaiting approval",
        .step = POSTING_ALERT_STEP_APPROVE, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_PUB_WAIT] = {.name = "pub_wait", .reason = "unknown unresolved",
        .step = POSTING_ALERT_STEP_RESOLVE, .arg = POSTING_ALERT_ARG_PUB,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_UNKNOWN_GAVE_UP] = {.name = "unknown_gave_up",
        .reason = "the channel's answer to a deletion was lost",
        .advice = "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online",
        .step = POSTING_ALERT_STEP_RESOLVE, .arg = POSTING_ALERT_ARG_PUB,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_CHANNEL_HALTED] = {.name = "channel_halted", .reason = "channel halted",
        .step = POSTING_ALERT_STEP_SWITCH_SET, .arg = POSTING_ALERT_ARG_CHANNEL,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_CHANNEL},
    [POSTING_ALERT_REFRESH_FAILED] = {.name = "refresh_failed", .reason = "refresh failed",
        .step = POSTING_ALERT_STEP_REFRESH_AUTH, .arg = POSTING_ALERT_ARG_CHANNEL,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_CHANNEL},
    [POSTING_ALERT_POST_GONE] = {.name = "post_gone", .reason = "post gone",
        .step = POSTING_ALERT_STEP_SHOW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_REJECTED_AFTER] = {.name = "rejected_after",
        .reason = "the channel rejected the post after it had taken it",
        .step = POSTING_ALERT_STEP_SHOW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_MANUAL_PACK] = {.name = "manual_pack", .reason = "manual pack to post",
        .step = POSTING_ALERT_STEP_MANUAL_POSTED, .arg = POSTING_ALERT_ARG_PUB,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_DESK_JOB] = {.name = "desk_job", .reason = "desk job queued",
        .step = POSTING_ALERT_STEP_DESK_CLAIM, .arg = POSTING_ALERT_ARG_JOB,
        .severity = POSTING_ALERT_SEVERITY_INFO},
    [POSTING_ALERT_DESK_STOPPED] = {.name = "desk_stopped", .reason = "desk run stopped",
        .step = POSTING_ALERT_STEP_CLEAR, .arg = POSTING_ALERT_ARG_SITE,
        .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_PUB_ATTENTION] = {.name = "pub_attention", .reason = "publication needs attention",
        .step = POSTING_ALERT_STEP_WITHDRAW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_WEEK_BATCH_INCOMPLETE] = {.name = "week_batch_incomplete",
        .reason = "week batch released incomplete",
        .step = POSTING_ALERT_STEP_REVIEW, .arg = POSTING_ALERT_ARG_NONE,
        .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_POST_MISSED] = {.name = "post_missed", .reason = "it was too late to send it",
        .step = POSTING_ALERT_STEP_SCHEDULE, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_POST,
        .advice = "schedule it again with at=now or a new time, or withdraw it",
        .sends = POSTING_SENDS},
    [POSTING_ALERT_APPROVAL_LOST] = {.name = "approval_lost", .reason = "a planned post lost its approval",
        .step = POSTING_ALERT_STEP_SHOW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_POST_FAILED] = {.name = "post_failed", .reason = "a planned post was not sent",
        .step = POSTING_ALERT_STEP_EDIT, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_POST},
    [POSTING_ALERT_LOOK_FAILED] = {.name = "look_failed",
        .reason = "for about a day no live post of this channel could be looked at",
        .advice = "look yourself whether the posts are online and check the key of the channel, then switch the channel on again; "
                  "a look that finds a post closes this alert too",
        .sends = POSTING_SENDS,
        .step = POSTING_ALERT_STEP_SWITCH_SET, .arg = POSTING_ALERT_ARG_CHANNEL,
        .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_NOT_SEEN] = {.name = "not_seen",
        .reason = "the channel took the post, but no look has seen it online yet",
        .advice = "look at the channel: if the post is online, there is nothing to do; if it is not, withdraw it and post it by hand",
        .step = POSTING_ALERT_STEP_SHOW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON,
        .closes = POSTING_ALERT_CLOSES_WITH_POST | POSTING_ALERT_CLOSES_WITH_PUB},
    [POSTING_ALERT_STAFF_BOT] = {.name = "staff_bot",
        .reason = "the staff bot is switched off: its last message did not surely reach your private staff group",
        .advice = "an owner calls rule_set with kind=notices to see why, repairs it and sets enabled=true again",
        .step = POSTING_ALERT_STEP_RULE_SET, .arg = POSTING_ALERT_ARG_NONE,
        .severity = POSTING_ALERT_SEVERITY_PERSON},
    [POSTING_ALERT_WEEK_CHANGED] = {.name = "week_changed",
        .reason = "an event of the week this post is about changed since its text was written",
        .advice = "read the post: if its text is now wrong, call edit, then approve",
        .sends = POSTING_SENDS,
        .step = POSTING_ALERT_STEP_SHOW, .arg = POSTING_ALERT_ARG_POST,
        .severity = POSTING_ALERT_SEVERITY_PERSON, .closes = POSTING_ALERT_CLOSES_WITH_POST}
};

static const char STOP_ACTIONS[12][POSTING_ALERT_STOP_ACTION_BYTES] = {
    "none", "Fix the playbook or its content.", "Wait for the console lock to be released.",
    "Fix the precondition and clear the stop.", "Sign in at the console.",
    "Clear the challenge or consent prompt at the console and clear the stop.",
    "Check the control at the console and clear the stop.",
    "Inspect the unexpected screen or popup at the console and clear the stop.",
    "Fix the preview and clear the stop.", "Check the submit gate and clear the stop.",
    "Check the screen at the console and clear the stop.",
    "Check the guest and network, then clear the stop."
};

static const char LOST_ANSWER_POST[] = "the channel gave no clear answer; the post may be online";
static const char LOST_ANSWER_EDIT[] = "the channel's answer was lost; the old text is online, the new one may be";
static const char SEEN_NOT_FOUND[] = "the channel does not find this message, but a person saw it: look there";

static const char *const WAIT_REASONS[6] = {
    "none", "manual channel", LOST_ANSWER_POST, "login or challenge", "auth failed", "desk content"
};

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

enum { DESK_STOP_REASONS_COUNT = 12 };

static const char DESK_STOP_REASONS[DESK_STOP_REASONS_COUNT][POSTING_ALERT_STOP_REASON_BYTES] = {
    "none", "playbook stop", "console locked", "precondition failed", "sign-in needed",
    "blocker or popup", "control stop", "unexpected screen", "preview differs",
    "submit gate closed", "model bad reply", "io failure"
};

static const posting_alert_step WAIT_STEPS[6] = {
    POSTING_ALERT_STEP_REVIEW,
    POSTING_ALERT_STEP_MANUAL_POSTED,
    POSTING_ALERT_STEP_RESOLVE,
    POSTING_ALERT_STEP_COMPLETE_CHALLENGE,
    POSTING_ALERT_STEP_REFRESH_AUTH,
    POSTING_ALERT_STEP_FIX_DESK_CONTENT
};

const char *posting_alerts_lost_answer_words(bool is_edit) {
    return is_edit ? LOST_ANSWER_EDIT : LOST_ANSWER_POST;
}

const char *posting_alerts_seen_not_found_words(void) {
    return SEEN_NOT_FOUND;
}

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
    if (reason <= POSTING_HALT_REPEATED_FAILURE || posting_halt_ends_by_itself(reason)) return posting_halt_word(reason, 0u);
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

static const char STAFF_KEY_WAITS[] = "the messages to the staff group wait: the key store does not give the key of their bot";

static const char *staff_reason_text(uint8_t reason) {
    if (reason == POSTING_ALERT_REASON_STAFF_NO_KEY) return STAFF_NO_KEY;
    return reason == POSTING_ALERT_REASON_STAFF_KEY_WAITS ? STAFF_KEY_WAITS : KINDS[POSTING_ALERT_STAFF_BOT].reason;
}

const char *posting_alerts_reason_text(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_PUB_WAIT) return ranged_reason(reason, WAIT_REASONS, EDITORIAL_WAIT_DESK_CONTENT, "unknown");
    if (kind == POSTING_ALERT_CHANNEL_HALTED) return channel_reason_text(reason);
    if (kind == POSTING_ALERT_REFRESH_FAILED) return posting_renew_word(reason);
    if (kind == POSTING_ALERT_PUB_ATTENTION) return ranged_reason(reason, ATTENTION_REASONS, POSTING_ALERT_REASON_ATTENTION_MAX, "unknown");
    if (kind == POSTING_ALERT_DESK_STOPPED) return reason < DESK_STOP_REASONS_COUNT ? DESK_STOP_REASONS[reason] : "unknown";
    if (kind == POSTING_ALERT_STAFF_BOT) return staff_reason_text(reason);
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

uint8_t posting_alerts_advice_sends(uint8_t kind) {
    if (kind == POSTING_ALERT_POST_GONE) return need_words_sends(NEED_WORDS_GONE);
    if (kind == POSTING_ALERT_REJECTED_AFTER) return need_words_sends(NEED_WORDS_REJECTED);
    return kind <= POSTING_ALERT_MAX ? KINDS[kind].sends : 0u;
}

const char *posting_alerts_step_name(posting_alert_step step) {
    if (step > POSTING_ALERT_STEP_MAX) return "none";
    return STEP_INFO[step].name != NULL ? STEP_INFO[step].name : "none";
}

posting_alert_tool posting_alerts_step_tool(posting_alert_step step) {
    posting_alert_tool out = {.kind = POSTING_ALERT_TOOL_NONE, .tool = 0u};
    if (step > POSTING_ALERT_STEP_MAX) return out;
    out.kind = STEP_INFO[step].tool_kind;
    out.tool = STEP_INFO[step].tool;
    return out;
}

static bool post_target_kind(uint8_t kind) {
    return kind == POSTING_ALERT_UNKNOWN_GAVE_UP || kind == POSTING_ALERT_POST_GONE || kind == POSTING_ALERT_REJECTED_AFTER ||
           kind == POSTING_ALERT_PUB_ATTENTION || kind == POSTING_ALERT_NOT_SEEN;
}

static posting_alert_step changed_step(uint8_t reason) {
    if (reason == POSTING_ALERT_REASON_ADDRESS) return POSTING_ALERT_STEP_EDIT;
    return reason == POSTING_ALERT_REASON_EVENT ? POSTING_ALERT_STEP_SHOW : KINDS[POSTING_ALERT_PUB_ATTENTION].step;
}

posting_alert_step posting_alerts_step_of(uint8_t kind, uint8_t reason, bool has_post) {
    if (kind == POSTING_ALERT_PUB_WAIT) return reason <= EDITORIAL_WAIT_DESK_CONTENT ? WAIT_STEPS[reason] : POSTING_ALERT_STEP_REVIEW;
    if (post_target_kind(kind) && !has_post) return POSTING_ALERT_STEP_REVIEW;
    if (kind == 0u || kind > POSTING_ALERT_MAX) return POSTING_ALERT_STEP_REVIEW;
    if (kind == POSTING_ALERT_PUB_ATTENTION) return changed_step(reason);
    return KINDS[kind].step;
}

bool posting_alerts_ends_by_itself(uint8_t kind, uint8_t reason) {
    if (kind == POSTING_ALERT_STAFF_BOT) return reason == POSTING_ALERT_REASON_STAFF_KEY_WAITS;
    return kind == POSTING_ALERT_CHANNEL_HALTED && posting_halt_ends_by_itself(reason);
}

posting_alert_action posting_alerts_action(uint8_t kind, uint8_t reason, bool has_post) {
    if (posting_alerts_ends_by_itself(kind, reason)) return (posting_alert_action){.name = "none", .arg = POSTING_ALERT_ARG_NONE};
    posting_alert_step step = posting_alerts_step_of(kind, reason, has_post);
    posting_alert_action action = {.name = posting_alerts_step_name(step), .arg = POSTING_ALERT_ARG_PUB};
    if (kind != POSTING_ALERT_PUB_WAIT && (!post_target_kind(kind) || has_post) && kind > 0u && kind <= POSTING_ALERT_MAX) {
        action.arg = KINDS[kind].arg;
    }
    return action;
}

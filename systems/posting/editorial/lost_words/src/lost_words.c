#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "systems/posting/editorial/lost_words/lost_words.h"

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char *const STALE_WORDS[EDITORIAL_STALE_PERSON_EDITS + 1] = {
    "the approval no longer counts.",
    "the event, a picture or a setting changed after the approval.",
    "the event is no longer in the calendar.",
    "the event was cancelled.",
    "a rule of the plan changed after the approval.",
    "the channel was taken out of use.",
    "a person writes a new text."
};

static bool words_known(const lost_words_plan *plan, posting_content_approval *found) {
    if (!posting_content_approval_of(plan->content, plan->post_id, found)) return false;
    if (found->earlier_why == POSTING_APPROVAL_OK || found->earlier_why >= APPROVAL_WORDS_NOT_HELD) return false;
    if (plan->approved_start_utc != found->event_start_utc) found->written_start_utc = plan->approved_start_utc;
    return found->earlier_why != POSTING_APPROVAL_EVENT_MOVED || found->event_start_utc != 0;
}

lost_words_step lost_words_with_number(lost_words_step step, core_str_t number) {
    if (core_narrow_u16(number.len, &step.typed_len)) step.typed = number.ptr;
    return step;
}

core_str_t lost_words_number(const lost_words_step *step) {
    return (core_str_t){.ptr = step->typed, .len = step->typed_len};
}

static const char *lost_words_rule_kind(uint8_t reason) {
    if (reason == POSTING_REASON_RESTRICTED_TERM) {
        return "\", a word that was added to the club's list after the approval";
    }
    return "\", and this channel takes no prices since then";
}

static const char *lost_words_rule_term_todo(bool in_name, bool is_online, bool all_quiet) {
    if (is_online) {
        return in_name ? "change the event name in the calendar, then call edit and approve it; or remove the word with"
                         " posting_rule_set with kind term_remove, then call edit and approve it;"
                         " or leave it as it is, then the post that is online stays as it is"
                       : "change the text with edit, then approve it; or remove the word with posting_rule_set with kind"
                         " term_remove, then call edit and approve it; or leave it as it is, then the post that is online stays as it is";
    }
    if (all_quiet) {
        return in_name ? "change the event name in the calendar, then call edit and approve it; or remove the word with"
                         " posting_rule_set with kind term_remove, then call edit and approve it;"
                         " every day left before the event is a quiet day; or withdraw it"
                       : "change the text with edit, then approve it; or remove the word with posting_rule_set with kind"
                         " term_remove, then call edit and approve it; every day left before the event is a quiet day; or withdraw it";
    }
    return in_name ? "change the event name in the calendar, then call edit and approve it; or remove the word with"
                     " posting_rule_set with kind term_remove, then call edit, approve it and schedule it again; or withdraw it"
                   : "change the text with edit, then approve it; or remove the word with posting_rule_set with kind"
                     " term_remove, then call edit, approve it and schedule it again; or withdraw it";
}

static const char *lost_words_rule_price_todo(bool in_name, bool is_online, bool all_quiet) {
    if (is_online) {
        return in_name ? "change the event name in the calendar, then call edit and approve it; or turn forbid_prices off with"
                         " posting_rule_set with kind cadence, then call edit and approve it;"
                         " or leave it as it is, then the post that is online stays as it is"
                       : "change the text with edit, then approve it; or turn forbid_prices off with posting_rule_set with kind"
                         " cadence, then call edit and approve it; or leave it as it is, then the post that is online stays as it is";
    }
    if (all_quiet) {
        return in_name ? "change the event name in the calendar, then call edit and approve it; or turn forbid_prices off with"
                         " posting_rule_set with kind cadence, then call edit and approve it;"
                         " every day left before the event is a quiet day; or withdraw it"
                       : "change the text with edit, then approve it; or turn forbid_prices off with posting_rule_set with kind"
                         " cadence, then call edit and approve it; every day left before the event is a quiet day; or withdraw it";
    }
    return in_name ? "change the event name in the calendar, then call edit and approve it; or turn forbid_prices off with"
                     " posting_rule_set with kind cadence, then call edit, approve it and schedule it again; or withdraw it"
                   : "change the text with edit, then approve it; or turn forbid_prices off with posting_rule_set with kind"
                     " cadence, then call edit, approve it and schedule it again; or withdraw it";
}

static const char *lost_words_rule_todo(const lost_words_rule *rule) {
    if (rule->reason == POSTING_REASON_RESTRICTED_TERM) {
        return lost_words_rule_term_todo(rule->in_event_name != 0u, rule->is_online != 0u, rule->all_quiet != 0u);
    }
    return lost_words_rule_price_todo(rule->in_event_name != 0u, rule->is_online != 0u, rule->all_quiet != 0u);
}

uint8_t lost_words_rule_sends(const lost_words_rule *rule) {
    return rule->all_quiet != 0u && rule->is_online == 0u ? 0u : POSTING_SENDS;
}

bool lost_words_rule_todo_of(const lost_words_rule *rule, const char **out_todo) {
    if (rule == NULL || out_todo == NULL) return false;
    if (rule->reason != POSTING_REASON_RESTRICTED_TERM && rule->reason != POSTING_REASON_FORBIDDEN_PRICE) return false;
    *out_todo = lost_words_rule_todo(rule);
    return true;
}

static void lost_words_put_escaped(posting_view_buf *buf, const char *quote, size_t len) {
    for (size_t index = 0u; index < len; index++) {
        unsigned char byte = (unsigned char)quote[index];
        char shown = quote[index];
        if (byte == '"') {
            posting_view_buf_cstr(buf, "\\\"");
        } else {
            if (core_ascii_control(byte)) shown = ' ';
            posting_view_buf_raw(buf, &shown, 1u);
        }
    }
}

enum { LOST_WORDS_QUOTE_ROOM = 256 };

static size_t lost_words_rule_quote(const lost_words_rule *rule, char out[LOST_WORDS_QUOTE_ROOM]) {
    answer_words_refusal refusal;
    if (rule == NULL || rule->text == NULL || rule->match_len == 0u) return 0u;
    if (rule->reason != POSTING_REASON_RESTRICTED_TERM && rule->reason != POSTING_REASON_FORBIDDEN_PRICE) return 0u;
    refusal = (answer_words_refusal){.text = {rule->text, rule->text_len}, .match_offset = rule->match_offset,
                                     .match_len = rule->match_len, .reason = rule->reason};
    return answer_words_quote(&refusal, out, LOST_WORDS_QUOTE_ROOM);
}

static void lost_words_rule_why_into(posting_view_buf *buf, const lost_words_rule *rule, bool *wrote) {
    char quoted[LOST_WORDS_QUOTE_ROOM];
    size_t len = lost_words_rule_quote(rule, quoted);
    size_t mark;
    if (wrote != NULL) *wrote = false;
    if (buf == NULL || buf->overflow || len == 0u) return;
    mark = buf->used;
    posting_view_buf_cstr(buf, "the text contains \"");
    lost_words_put_escaped(buf, quoted, len);
    posting_view_buf_cstr(buf, lost_words_rule_kind(rule->reason));
    if (buf->overflow) {
        buf->used = mark;
        buf->overflow = false;
        return;
    }
    if (wrote != NULL) *wrote = true;
}

bool lost_words_rule_why(posting_view_buf *buf, const lost_words_rule *rule) {
    bool wrote = false;
    lost_words_rule_why_into(buf, rule, &wrote);
    return wrote;
}

void lost_words_rule_write_why(posting_view_buf *buf, const lost_words_rule *rule) {
    lost_words_rule_why_into(buf, rule, NULL);
}

bool lost_words_rule_parts(posting_view_buf *buf, const lost_words_rule *rule) {
    char quoted[LOST_WORDS_QUOTE_ROOM];
    size_t len = lost_words_rule_quote(rule, quoted);
    size_t mark;
    if (buf == NULL || buf->overflow || len == 0u) return false;
    mark = buf->used;
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", "the text contains \"");
    lost_words_put_escaped(buf, quoted, len);
    posting_view_buf_cstr(buf, lost_words_rule_kind(rule->reason));
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, lost_words_rule_todo(rule));
    posting_view_buf_put_shut(buf, lost_words_rule_sends(rule));
    if (buf->overflow) {
        buf->used = mark;
        buf->overflow = false;
        return false;
    }
    return true;
}

__attribute__((noinline)) static void say_earlier_why(posting_view_buf *buf, const posting_content_state *content,
                                                      const posting_content_approval *found) {
    approval_words_case item = {.content = content, .found = found, .why = found->earlier_why};
    approval_words_put_why(buf, &item);
}

void lost_words_why(posting_view_buf *buf, const lost_words_plan *plan) {
    posting_content_approval found;
    if (words_known(plan, &found)) {
        say_earlier_why(buf, plan->content, &found);
        return;
    }
    posting_view_buf_cstr(buf, STALE_WORDS[plan->stale_reason <= EDITORIAL_STALE_PERSON_EDITS ? plan->stale_reason : 0]);
}

static lost_words_step number_step(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_without_number(content, post_id)};
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "the old post is online, but Simple does not know its number: call resolve, it says how to give the number or how to"
                " send the new text as a new post";
    step.sends = POSTING_SENDS;
    return step;
}

lost_words_step lost_words_settle(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_unclear_pub(content, post_id, 0u)};
    if (step.pub_id == NULL) return number_step(content, post_id);
    step.action = "resolve";
    step.todo = "look whether this post is online and call resolve; after that, call edit for the new text and approve it, and schedule it"
                " only if it is not online";
    step.quiet_kind = LOST_WORDS_QUIET_SETTLE;
    step.names_a_day = 1u;
    step.sends = POSTING_SENDS;
    return step;
}

void lost_words_put_action(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, step->action);
    if (step->pub_id != NULL) {
        posting_view_buf_part(buf, POSTING_PART_PUB, " pub_id=");
        posting_view_buf_hex(buf, step->pub_id, EDITORIAL_ID_BYTES);
    } else {
        posting_view_buf_part(buf, POSTING_PART_OTHER, " post_id=");
        posting_view_buf_hex(buf, post_id, EDITORIAL_ID_BYTES);
    }
}

static const char *const LOST_WORDS_QUIET_TODOS[LOST_WORDS_QUIET_COUNT] = {
    [LOST_WORDS_QUIET_EDIT] = "look at it with show, then call edit, approve it; every day left before the event is a quiet day;"
                              " or withdraw it",
    [LOST_WORDS_QUIET_APPROVE] = "look at it with show, then approve it; every day left before the event is a quiet day; or withdraw it",
    [LOST_WORDS_QUIET_SCHEDULE] = "every day left before the event is a quiet day; or withdraw it",
    [LOST_WORDS_QUIET_WRITE_AGAIN] = "look at it with show, then withdraw it, call edit, approve it; every day left before the event"
                                     " is a quiet day",
    [LOST_WORDS_QUIET_REPLACE] = "withdraw it, then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_SETTLE] = "look whether this post is online and call resolve; after that, call edit for the new text and"
                                " approve it; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_ONLINE_EDIT] = "look at it with show, then call edit, approve it; every day left before the event is a quiet"
                                     " day; withdraw would take back the post that is online",
    [LOST_WORDS_QUIET_ONLINE_APPROVE] = "look at it with show, then approve it; every day left before the event is a quiet day;"
                                        " or reject it, then the post that is online stays as it is",
    [LOST_WORDS_QUIET_ONLINE_SCHEDULE] = "every day left before the event is a quiet day; withdraw would take back the post that"
                                         " is online",
    [LOST_WORDS_QUIET_ONLINE_WRITE_AGAIN] = "look at it with show, then withdraw it, which takes back the post that is online, call"
                                           " edit, approve it; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_ONLINE_REPLACE] = "this channel cannot change the post that is online; if its text is wrong, call withdraw (if"
                                       " an alert then says that the old post is still online, do what it says first), then edit, approve:"
                                       " it goes out as a new post; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_ONLINE_REPLACE_DRAFT] = "this channel cannot change the post that is online; if its text is right, reject the new"
                                             " one; if it is wrong, call withdraw (if an alert then says that the old post is still online,"
                                             " do what it says first), then edit, approve: it goes out as a new post; every day left before"
                                             " the event is a quiet day",
    [LOST_WORDS_QUIET_TOO_LONG_STALE] = "call edit, then approve (shorten the text first); every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_TOO_LONG_APPROVED] = "call withdraw, then edit with a shorter text, approve; every day left before the event is a"
                                          " quiet day",
    [LOST_WORDS_QUIET_PLAN_WITHDRAW] = "call withdraw, then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_NO_CHANGE] = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call"
                                        " withdraw to take it down, then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_NO_WAY] = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call"
                                     " withdraw and do what its answer says; then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_BY_A_PERSON] = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call"
                                          " withdraw and do what its answer says; then edit, approve; every day left before the event is a"
                                          " quiet day",
    [LOST_WORDS_QUIET_HELD_HIDDEN] = "publish it there first; then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_SEND_REFUSED] = "call withdraw, then edit, approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_FREE] = "every day left before the event is a quiet day; or withdraw it",
    [LOST_WORDS_QUIET_HELD_STALE_PUBLIC] = "call edit, then approve; every day left before the event is a quiet day",
    [LOST_WORDS_QUIET_HELD_OLDER_PACK] = "settle the older text first, its row in waiting says how; every day left before the event is"
                                         " a quiet day"
};

static const lost_words_step STEPS[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = {.action = "edit", .quiet_kind = LOST_WORDS_QUIET_EDIT,
     .sends = POSTING_SENDS, .names_a_day = 1u, .todo = "look at it with show, then call edit, approve it and schedule it again; or withdraw it"},
    [POST_MOVES_APPROVE] = {.action = "approve", .quiet_kind = LOST_WORDS_QUIET_APPROVE,
     .sends = POSTING_SENDS, .names_a_day = 1u, .todo = "look at it with show, then approve it and schedule it again; or withdraw it"},
    [POST_MOVES_SCHEDULE] = {.action = "schedule", .quiet_kind = LOST_WORDS_QUIET_SCHEDULE,
     .sends = POSTING_SENDS, .names_a_day = 1u, .todo = "schedule it again with at=now or a new time; or withdraw it"},
    [POST_MOVES_WRITE_AGAIN] = {.action = "withdraw", .names_a_day = 1u, .sends = POSTING_SENDS, .quiet_kind = LOST_WORDS_QUIET_WRITE_AGAIN,
                                .todo = "look at it with show, then withdraw it, call edit, approve it and schedule it again"},
    [POST_MOVES_COMPOSE] = {.action = "withdraw", .sends = POSTING_SENDS, .todo = "withdraw it; to post it all the same, write it with compose"},
    [POST_MOVES_PUBLISH_EVENT] = {.action = "show",
                                  .todo = "publish the event in the calendar first, then call show again; or withdraw it"},
    [POST_MOVES_WITHDRAW] = {.action = "withdraw", .todo = "nothing can go out for this event any more; call withdraw to close this post"},
    [POST_MOVES_REJECT] = {.action = "reject", .todo = "reject it"},
    [POST_MOVES_REPLACE] = {.action = "withdraw", .sends = POSTING_SENDS, .names_a_day = 1u, .quiet_kind = LOST_WORDS_QUIET_REPLACE,
                            .todo = "withdraw it, then edit, approve and schedule it"},
    [POST_MOVES_LEAVE] = {.action = "show", .todo = "nothing can go out for this event any more"}
};

static const lost_words_step SET_THE_PLACE = {
    .action = "route_ids_set",
    .todo = "set the channel's destination again with route_ids_set, then look at it with show for the next step; or withdraw it"};

static const char REPLACE[] = "this channel cannot change the post that is online; if its text is wrong, call withdraw (if an alert then says that the old"
                              " post is still online, do what it says first), then edit, approve and schedule it: it goes out as a new post";

static const char *const TODO_ONLINE[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = "look at it with show, then call edit, approve it and schedule it again; withdraw would take back the post that is online",
    [POST_MOVES_APPROVE] = "look at it with show, then approve it and schedule it again; or reject it, then the post that is online stays as it is",
    [POST_MOVES_SCHEDULE] = "schedule it again with at=now or a new time; withdraw would take back the post that is online",
    [POST_MOVES_WRITE_AGAIN] = "look at it with show, then withdraw it, which takes back the post that is online, call edit, approve it and schedule it again",
    [POST_MOVES_COMPOSE] = "withdraw it, which takes back the post that is online; to post it all the same, write it with compose",
    [POST_MOVES_PUBLISH_EVENT] = "publish the event in the calendar first, then call show again; withdraw would take back the post that is online",
    [POST_MOVES_WITHDRAW] = "nothing can go out for this event any more; call withdraw to close this post, it also takes back the post that is online",
    [POST_MOVES_REJECT] = "the new text can not go out any more; call reject to close it, then the post that is online stays as it is",
    [POST_MOVES_REPLACE] = REPLACE,
    [POST_MOVES_LEAVE] = "the new text can not go out any more; the post that is online stays as it is, withdraw would take it back"
};

static const uint8_t TODO_ONLINE_QUIET[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = LOST_WORDS_QUIET_ONLINE_EDIT,
    [POST_MOVES_APPROVE] = LOST_WORDS_QUIET_ONLINE_APPROVE,
    [POST_MOVES_SCHEDULE] = LOST_WORDS_QUIET_ONLINE_SCHEDULE,
    [POST_MOVES_WRITE_AGAIN] = LOST_WORDS_QUIET_ONLINE_WRITE_AGAIN
};

static const uint8_t SENDS_ONLINE[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = POSTING_SENDS,
    [POST_MOVES_APPROVE] = POSTING_SENDS,
    [POST_MOVES_SCHEDULE] = POSTING_SENDS,
    [POST_MOVES_WRITE_AGAIN] = POSTING_SENDS,
    [POST_MOVES_COMPOSE] = POSTING_SENDS,
    [POST_MOVES_REPLACE] = POSTING_SENDS
};

static const char CHANGE_WHAT_CAME[] = "look at it with show, then approve it again for the message that is online; or withdraw it";

static const char REPLACE_DRAFT[] = "this channel cannot change the post that is online; if its text is right, reject the new one; if it is wrong,"
                                    " call withdraw (if an alert then says that the old post is still online, do what it says first), then edit,"
                                    " approve and schedule it: it goes out as a new post";

static bool changes_what_came(const posting_content_approval *found, post_moves_step named) {
    return named == POST_MOVES_APPROVE && found->approve_again != 0 && found->lost_why == POSTING_APPROVAL_OLD_CAME;
}

static lost_words_step lost_words_online_step(lost_words_step step, post_moves_step named,
                                              const posting_content_approval *found, uint8_t post_state) {
    step.todo = named == POST_MOVES_REPLACE && post_state == EDITORIAL_POST_DRAFT ? REPLACE_DRAFT : TODO_ONLINE[named];
    step.quiet_kind = named == POST_MOVES_REPLACE
        ? (post_state == EDITORIAL_POST_DRAFT ? LOST_WORDS_QUIET_ONLINE_REPLACE_DRAFT : LOST_WORDS_QUIET_ONLINE_REPLACE)
        : TODO_ONLINE_QUIET[named];
    step.sends = SENDS_ONLINE[named];
    if (changes_what_came(found, named)) {
        step.todo = CHANGE_WHAT_CAME;
        step.quiet_kind = LOST_WORDS_QUIET_NONE;
        step.names_a_day = 0u;
        step.sends = POSTING_SENDS;
    }
    return step;
}

lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    const lost_words_step settle = lost_words_settle(content, post_id);
    posting_content_approval found;
    lost_words_step step;
    post_moves_step named;
    if (settle.pub_id != NULL) return settle;
    if (!posting_content_approval_of(content, post_id, &found)) found = (posting_content_approval){0};
    named = post_moves_named(&found, post_state);
    step = STEPS[named];
    if (named == POST_MOVES_APPROVE && posting_content_waits_for_its_place(content, post_id)) return SET_THE_PLACE;
    if (!post_moves_is_online(&found)) return step;
    return lost_words_online_step(step, named, &found, post_state);
}

lost_words_step lost_words_quiet_text(bool all_quiet, lost_words_step step) {
    if (!all_quiet) return step;
    if (step.quiet_kind != LOST_WORDS_QUIET_NONE && step.quiet_kind < LOST_WORDS_QUIET_COUNT) {
        step.todo = LOST_WORDS_QUIET_TODOS[step.quiet_kind];
    }
    if (step.names_a_day != 0u) step.sends = 0u;
    return step;
}

static const uint8_t LOST_WORDS_HELD_QUIET[HELD_WORDS_ROWS] = {
    [HELD_WORDS_NO_CHANGE] = LOST_WORDS_QUIET_HELD_NO_CHANGE,
    [HELD_WORDS_NO_WAY] = LOST_WORDS_QUIET_HELD_NO_WAY,
    [HELD_WORDS_BY_A_PERSON] = LOST_WORDS_QUIET_HELD_BY_A_PERSON,
    [HELD_WORDS_HIDDEN] = LOST_WORDS_QUIET_HELD_HIDDEN,
    [HELD_WORDS_SEND_REFUSED] = LOST_WORDS_QUIET_HELD_SEND_REFUSED,
    [HELD_WORDS_FREE] = LOST_WORDS_QUIET_HELD_FREE,
    [HELD_WORDS_STALE_PUBLIC] = LOST_WORDS_QUIET_HELD_STALE_PUBLIC,
    [HELD_WORDS_OLDER_PACK] = LOST_WORDS_QUIET_HELD_OLDER_PACK
};

lost_words_step lost_words_held_step(held_words_row row, held_words_step held, uint8_t names_a_day) {
    return (lost_words_step){.action = held.action, .todo = held.todo, .sends = held.sends,
                             .quiet_kind = row < HELD_WORDS_ROWS ? LOST_WORDS_HELD_QUIET[row] : LOST_WORDS_QUIET_NONE,
                             .names_a_day = names_a_day};
}

lost_words_step lost_words_quiet_short(bool all_quiet, lost_words_step step, uint8_t state) {
    if (step.names_a_day != 0u) {
        step.quiet_kind = state == EDITORIAL_POST_STALE_STATE ? LOST_WORDS_QUIET_TOO_LONG_STALE
                                                             : LOST_WORDS_QUIET_TOO_LONG_APPROVED;
    }
    return lost_words_quiet_text(all_quiet, step);
}

lost_words_step lost_words_quiet_plan(bool all_quiet, lost_words_step step) {
    if (step.names_a_day != 0u && step.quiet_kind == LOST_WORDS_QUIET_NONE) {
        step.quiet_kind = LOST_WORDS_QUIET_PLAN_WITHDRAW;
    }
    return lost_words_quiet_text(all_quiet, step);
}

#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

static bool ticket_ours(const call_request *event) {
    if (event->ticket.tool != POSTING_COMPOSE_TOOL || event->ticket.reserved != 0) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool address_ours(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == ev_view_base(view) / EV_SCOPE_KINDS;
}

static bool load_run_books_ready(const posting_compose_run *run) {
    const void *const books[] = {run->access, run->posts, run->rules, run->content,
                                 run->publications, run->drafting, run->alerts,
                                 run->follow, run->marks};
    for (size_t index = 0u; index < sizeof books / sizeof books[0]; index++) {
        if (books[index] == NULL) return false;
    }
    return true;
}

static bool load_run(const ev_view *view, posting_compose_run *run) {
    uint32_t room = 0;
    run->scratch = ev_scratch(run->out, &room);
    run->access = posting_compose_read_access(view);
    run->posts = posting_compose_read_posts(view);
    run->rules = posting_compose_read_rules(view);
    run->content = posting_compose_read_content(view);
    run->publications = posting_compose_read_publications(view);
    run->drafting = posting_compose_read_drafting(view);
    run->alerts = posting_compose_read_alerts(view);
    run->follow = posting_compose_read_follow(view);
    run->marks = posting_compose_read_marks(view);
    if (run->scratch == NULL || room < sizeof *run->scratch) return false;
    posting_approve_reset(&run->scratch->approve_ask);
    return load_run_books_ready(run);
}

bool posting_compose_caller_may(const posting_compose_run *run) {
    const call_ticket *ticket = &run->call->ticket;
    if (ticket->caller != CALL_CALLER_PERSON || ticket->person == 0) {
        posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_CALLER_CLASS,
                               "Refused: only an active person may use the posting tool.\n");
        return false;
    }
    if (posting_ask_role_of(run->access, ticket->person) >= POSTING_ROLE_EDITOR) return true;
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_ROLE_DENIED,
                           "Refused: you do not have permission for this posting action.\n");
    return false;
}

bool posting_compose_channel_takes_drafts(const posting_compose_run *run, uint8_t channel) {
    posting_content_channel *slot = &run->scratch->channel;
    if (posting_content_channel_of(run->content, channel, slot) && slot->has_desc == 1u && slot->enabled == 1u) {
        return true;
    }
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_BAD_CHANNEL,
                           "Refused: the channel is not set up or is disabled.\n");
    return false;
}

void posting_compose_put_rule_refusal(posting_view_buf *words, core_str_t text, const rules_text_answer *answer) {
    uint8_t reason = rules_posting_reason(answer->reason);
    size_t keep = words->cap;
    answer_words_refusal refusal = {.text = text, .match_offset = answer->match_offset,
                                    .match_len = answer->match_len, .reason = reason};
    if (answer->reason != RULES_REFUSE_RESTRICTED_TERM && answer->reason != RULES_REFUSE_PRICE) {
        posting_view_buf_cstr(words, "Refused: post text is not valid UTF-8.");
        return;
    }
    if (keep > 1u) words->cap = keep - 1u;
    answer_words_text_refusal(words, &refusal);
    if (words->overflow || words->used == 0u) {
        words->used = 0u;
        words->overflow = false;
        posting_view_buf_cstr(words, reason == POSTING_REASON_RESTRICTED_TERM
                                         ? "Refused: post text contains a restricted term."
                                         : "Refused: post text contains a forbidden price.");
    }
    words->cap = keep;
}

static void posting_compose_refuse_quote(const posting_compose_run *run, const posting_compose_input *input,
                                         const rules_text_answer *answer) {
    uint8_t reason = rules_posting_reason(answer->reason);
    posting_view_buf words = {.data = run->scratch->words, .cap = sizeof run->scratch->words};
    posting_compose_answer reply = {.audit_outcome = POSTING_AUDIT_REFUSED, .reason = reason};
    posting_compose_put_rule_refusal(&words, input->text, answer);
    posting_view_buf_raw(&words, "\n", 1u);
    reply.words = (core_str_t){words.data, words.used};
    posting_compose_answer_call(run, &reply);
}

static bool rules_allow_text(const posting_compose_run *run, const posting_compose_input *input) {
    rules_text_answer *answer = &run->scratch->text_answer;
    rules_post_text_req req = {.bytes = (const uint8_t *)input->text.ptr, .length = input->text.len,
                               .channel = input->channel};
    rules_check_post_text(run->rules, &req, answer);
    if (answer->allowed == 1u) return true;
    if (answer->reason == RULES_REFUSE_RESTRICTED_TERM || answer->reason == RULES_REFUSE_PRICE) {
        posting_compose_refuse_quote(run, input, answer);
    } else {
        posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_INVALID_UTF8,
                               "Refused: post text is not valid UTF-8.\n");
    }
    return false;
}

static bool channel_holds_text(const posting_compose_run *run, const posting_compose_input *input) {
    posting_length size;
    posting_compose_answer answer = {.audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_TOO_LONG,
                                     .pictured = input->pictured};
    if (posting_length_fits(&run->scratch->channel.desc, input->text, input->pictured, &size)) return true;
    answer.units = size.units;
    answer.limit = size.limit;
    answer.bare_limit = size.bare_limit;
    posting_compose_answer_call(run, &answer);
    return false;
}

static bool channel_has_its_picture(const posting_compose_run *run, const posting_compose_input *input) {
    if (input->pictured || run->scratch->channel.desc.image_min == 0) return true;
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_BAD_ARGS,
                           "Refused: this channel needs a picture; add image_url, the address of the finished picture.\n");
    return false;
}

static void name_poster(editorial_post_drafted *fact) {
    static const char name[POSTING_COMPOSE_NAME_BYTES] = {'p', 'o', 's', 't', 'e', 'r'};
    memcpy(fact->images, name, sizeof name);
    fact->image_count = 1u;
}

static bool build_draft(const posting_compose_run *run, const posting_compose_input *input) {
    posts_draft_req *req = &run->scratch->draft_req;
    editorial_post_drafted *fact = &req->fact;
    memset(req, 0, sizeof *req);
    if (!posting_compose_event_id(input->brand, input->key, fact->event_id)) return false;
    if (!drafting_post_id(fact->event_id, input->channel, input->lang, fact->post_id)) return false;
    if (!sha256_of(input->text.ptr, input->text.len, fact->source_hash)) return false;
    fact->event_start_utc = input->start_utc;
    fact->revision = 1u;
    fact->editor = run->call->ticket.person;
    memcpy(&fact->text_bytes, &input->text.len, sizeof fact->text_bytes);
    fact->channel = input->channel;
    fact->brand = input->brand;
    memcpy(fact->lang, input->lang, EDITORIAL_LANG_BYTES);
    fact->origin = EDITORIAL_ORIGIN_PERSON;
    req->text = input->text.ptr;
    req->actor = POSTS_ACTOR_PERSON;
    return true;
}

static bool key_is_new(const posting_compose_run *run) {
    const uint8_t *post_id = run->scratch->draft_req.fact.post_id;
    posting_compose_answer answer = {
        .words = core_str_from_cstr("Refused: a post with this key exists; edit it instead.\n"), .post_id = post_id,
        .audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION};
    if (posts_find(run->posts, post_id) == NULL) return true;
    posting_compose_answer_call(run, &answer);
    return false;
}

static bool posts_accept(const posting_compose_run *run) {
    posting_compose_scratch *room = run->scratch;
    const char *words = "Refused: this post cannot be created.\n";
    if (posts_create(run->posts, &room->draft_req, &room->draft_fact, &room->rejected)) return true;
    if (room->rejected.reason == POSTING_REASON_POSTS_FULL) words = "Refused: the list of posts is full.\n";
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, room->rejected.reason, words);
    return false;
}

_Static_assert(offsetof(editorial_draft_wanted, actor) == sizeof(editorial_post_drafted),
               "editorial_draft_wanted starts with editorial_post_drafted");

static named_nights_ask names_ask_of(const posting_compose_run *run) {
    const editorial_post_drafted *fact = &run->scratch->draft_fact;
    return (named_nights_ask){.content = run->content, .week = &run->alerts->week, .post_id = fact->post_id, .event_id = fact->event_id,
                              .now_utc = run->now_utc, .start_utc = fact->event_start_utc};
}

static core_str_t ask_about_days(const posting_compose_run *run, const posting_compose_input *input, posting_view_buf *words) {
    const named_nights_ask ask = names_ask_of(run);
    const size_t start = words->used;
    named_nights_put_days(words, &ask, input->names, input->text);
    return (core_str_t){words->data + start, words->used - start};
}

static core_str_t changed_signs(const posting_compose_run *run, posting_view_buf *words) {
    if (run->scratch->signs.tabs + run->scratch->signs.breaks == 0u) return (core_str_t){0};
    text_signs_say_changed(words, &run->scratch->signs);
    return (core_str_t){words->data, words->used};
}

static void answer_created(const posting_compose_run *run, const posting_compose_input *input, int64_t now_utc) {
    posting_compose_answer answer = {.post_id = run->scratch->draft_fact.post_id, .created = true,
                                     .named = input->names->fact.count, .watch_start_utc = input->start_utc, .zone = &run->rules->zone,
                                     .watch_full = week_watch_full(&run->alerts->week, now_utc),
                                     .audit_outcome = POSTING_AUDIT_ALLOWED, .reason = POSTING_REASON_OK,
                                     .next = core_str_from_cstr(
                                         "next: show the post, then approve it with the content hash shown\n")};
    posting_view_buf changed = {.data = run->scratch->words, .cap = sizeof run->scratch->words};
    if (input->pictured) {
        answer.picture = input->image;
        answer.next = core_str_from_cstr("next: open this address once and look at the picture before you approve; "
                                         "then show the post and approve it with the content hash shown\n");
    }
    answer.words = changed_signs(run, &changed);
    if (answer.words.len > 0) answer.stored = input->text;
    answer.asks = ask_about_days(run, input, &changed);
    posting_compose_answer_call(run, &answer);
}

static bool names_are_refused(const posting_compose_run *run, const posting_compose_input *input) {
    posting_view_buf words = {.data = run->scratch->words, .cap = sizeof run->scratch->words};
    posting_compose_answer answer = {.audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_BAD_ARGS};
    const named_nights_ask ask = names_ask_of(run);
    if (!named_nights_refused(&words, &ask, input->names)) return false;
    posting_view_buf_raw(&words, "\n", 1u);
    answer.words = (core_str_t){words.data, words.used};
    posting_compose_answer_call(run, &answer);
    return true;
}

static bool store_names(const posting_compose_run *run, const posting_compose_input *input) {
    return input->names->is_new == 0 || posting_compose_emit_names(run->out, &input->names->fact);
}

static void store_draft(const posting_compose_run *run, const posting_compose_input *input) {
    posting_compose_scratch *room = run->scratch;
    unsigned char *tail;
    if ((input->pictured && !posting_compose_store_picture(run)) || !store_names(run, input)) return;
    memset(&room->wanted, 0, sizeof room->wanted);
    memcpy(&room->wanted, &room->draft_fact, sizeof room->draft_fact);
    room->wanted.actor = POSTS_ACTOR_PERSON;
    tail = posting_compose_emit_draft_wanted(run->out, &room->wanted, room->draft_fact.text_bytes);
    if (tail == NULL) return;
    memcpy(tail, input->text.ptr, input->text.len);
    ev_commit(run->out);
    answer_created(run, input, run->now_utc);
}

static bool draft_allowed(const posting_compose_run *run, const posting_compose_input *input) {
    if (!key_is_new(run) || !posting_compose_channel_takes_drafts(run, input->channel)) return false;
    if (input->pictured && !posting_compose_picture_allowed(run, input->image, input->channel, NULL)) return false;
    if (!rules_allow_text(run, input) || !channel_holds_text(run, input)) return false;
    return channel_has_its_picture(run, input) && posts_accept(run);
}

static void compose_new(const posting_compose_run *run, const posting_compose_input *input) {
    if (!build_draft(run, input)) {
        posting_compose_refuse(run, POSTING_AUDIT_INVALID, POSTING_REASON_BAD_ARGS, "Refused: invalid argument.\n");
        return;
    }
    if (input->pictured) name_poster(&run->scratch->draft_req.fact);
    if (!draft_allowed(run, input) || names_are_refused(run, input)) return;
    if (input->pictured && !posting_compose_key_keeps_picture(run, run->scratch->draft_fact.event_id, input->image)) return;
    if (input->pictured && !posting_compose_picture_ready(run, run->scratch->draft_fact.event_id, input->image)) return;
    store_draft(run, input);
}

__attribute__((noinline)) static void compose_post(const posting_compose_run *run, core_str_t tail) {
    posting_compose_input input;
    memset(&input, 0, sizeof input);
    memset(&run->scratch->names, 0, sizeof run->scratch->names);
    input.names = &run->scratch->names;
    if (!posting_compose_caller_may(run) || !posting_compose_parse(run, tail, &input)) return;
    if (input.proposing) {
        posting_compose_week_propose(run, &input);
        return;
    }
    if (input.replacing) {
        posting_compose_replace(run, &input);
        return;
    }
    compose_new(run, &input);
}

void posting_compose_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    posting_compose_run run;
    uint32_t tail_bytes = 0;
    const unsigned char *tail;
    if (head == NULL || view == NULL || event == NULL || out == NULL) return;
    if (!ticket_ours(event) || !address_ours(view, event)) return;
    memset(&run, 0, sizeof run);
    run.call = event;
    run.out = out;
    run.now_utc = head->time_us / CORE_MICROS_PER_SECOND;
    tail = ev_view_tail(view, &tail_bytes);
    if (!load_run(view, &run)) {
        posting_compose_refuse(&run, POSTING_AUDIT_REFUSED, POSTING_REASON_UNAVAILABLE,
                               "Failed: the posting tool is not available; nothing was changed.\n");
        return;
    }
    if (tail_bytes != event->args_bytes) tail = NULL;
    compose_post(&run, (core_str_t){.ptr = (const char *)tail, .len = tail == NULL ? 0u : tail_bytes});
}

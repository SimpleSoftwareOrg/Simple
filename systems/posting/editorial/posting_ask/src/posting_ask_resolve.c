#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

_Static_assert(MESSAGE_NUMBER_MAX == CHANNELS_CALL_REF_MAX, "a kept number fits into a call to the channel");

typedef void (*posting_ask_settle_fn)(const posting_ask_run *run, posting_ask_unclear *item);

static void refuse_with_look(const posting_ask_run *run, posting_ask_unclear *item, uint8_t reason) {
    posting_view_buf_cstr(&item->buf, " ");
    resolve_words_look(&item->buf, &item->words);
    posting_ask_refuse_saying(run, item->record->post_id, reason, &item->buf);
}

static bool put_owner(const posting_ask_run *run, posting_ask_unclear *item) {
    const posts_entry *entry = item->owner == NULL ? NULL : posts_find(run->facts.posts, item->owner->post_id);
    if (entry == NULL) return false;
    const approval_words_post post = posting_ask_words_post_of(&run->facts, entry);
    const posting_when_place place = posting_ask_place_of(&run->facts, entry);
    const posting_when_moment start = schedule_choice_moment(run->facts.rules, approval_words_start(&post));
    resolve_words_taken(&item->buf, entry->post_id, &place, &start);
    return true;
}

void posting_ask_why_no(const posting_ask_run *run, posting_ask_unclear *item, resolve_words_no why, uint8_t reason) {
    if (why != RESOLVE_WORDS_NO_TAKEN || !put_owner(run, item)) resolve_words_refuse(&item->buf, why);
    if (why == RESOLVE_WORDS_NO_CLEAR || why == RESOLVE_WORDS_NO_WAITS) posting_ask_refuse_saying(run, item->record->post_id, reason, &item->buf);
    else refuse_with_look(run, item, reason);
}

void posting_ask_answer_settled(const posting_ask_run *run, const posting_ask_unclear *item) {
    posting_ask_answer_spec spec = {.post_id = item->record->post_id, .revision = item->record->revision,
                                    .count = item->record->channel, .outcome = POSTING_OUTCOME_OK,
                                    .audit_outcome = POSTING_AUDIT_ALLOWED, .tail = item->buf.data};
    if (item->buf.overflow || !posting_values_narrow_u16(item->buf.used, &spec.tail_bytes)) spec.tail_bytes = 0u;
    posting_ask_emit_reply(run, &spec);
}

static void settle_look(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_ask(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

static void settle_left(const posting_ask_run *run, posting_ask_unclear *item) {
    const editorial_pub_failed_report report = resolve_case_left(item->record, run->call->ticket.person);
    if (!posting_ask_emit_pub_failed(run->out, &report)) return;
    resolve_words_left(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

static message_number_service service_of(uint8_t service) {
    if (service == CHANNELS_SERVICE_BOT) return MESSAGE_NUMBER_BOT;
    if (service == CHANNELS_SERVICE_SOCIAL_FEED) return MESSAGE_NUMBER_FEED;
    return service == CHANNELS_SERVICE_BUSINESS ? MESSAGE_NUMBER_BUSINESS : MESSAGE_NUMBER_NONE;
}

resolve_words_no posting_ask_read_number(const posting_ask_run *run, posting_ask_unclear *item, bool is_missing) {
    const publications_record *record = item->record;
    resolve_case_number_ask ask = {.given = {item->request.message, item->request.url},
                                   .service = service_of(item->service),
                                   .is_corrected = item->words.is_refused & item->words.is_typed,
                                   .is_edit = is_missing ? 1u : item->words.is_edit};
    resolve_words_no why;
    if (is_missing) ask.known = publications_remote_id(run->facts.pubs, record);
    else if (item->words.is_edit != 0) ask.known = pub_follow_number_before(run->facts.pubs, record);
    why = resolve_case_read_number(run->facts.content, record, &ask, &item->number);
    if (is_missing || why != RESOLVE_WORDS_NO_CLEAR) return why;
    if (message_number_same(message_number_text(&item->number), ask.known, true)) return why;
    item->owner = pub_follow_number_owner(run->facts.follow, run->facts.pubs, record, message_number_text(&item->number));
    return item->owner == NULL ? why : RESOLVE_WORDS_NO_TAKEN;
}

bool posting_ask_emit_online(const posting_ask_run *run, const posting_ask_unclear *item, int64_t live_utc, bool bare) {
    core_str_t number = bare ? (core_str_t){NULL, 0} : message_number_text(&item->number);
    core_str_t url = bare ? (core_str_t){NULL, 0} : item->request.url;
    editorial_pub_live_report report = resolve_case_online(item->record, run->call->ticket.person, live_utc);
    unsigned char *tail;
    if (!posting_values_narrow_u16(number.len, &report.remote_id_bytes)) return false;
    if (!posting_values_narrow_u16(url.len, &report.url_bytes)) return false;
    tail = posting_ask_emit_pub_live(run->out, &report, (uint32_t)report.remote_id_bytes + report.url_bytes);
    if (tail == NULL) return false;
    if (number.len > 0) memcpy(tail, number.ptr, number.len);
    if (url.len > 0) memcpy(tail + number.len, url.ptr, url.len);
    ev_commit(run->out);
    return true;
}

static void settle_online(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_no read = posting_ask_read_number(run, item, false);
    resolve_words_no why = resolve_case_check_number(item->record, &item->words, &item->number, read);
    if (why != RESOLVE_WORDS_NO_CLEAR) {
        posting_ask_why_no(run, item, why, POSTING_REASON_BAD_ARGS);
        return;
    }
    if (!posting_ask_emit_online(run, item, item->words.now_utc, false)) return;
    resolve_words_online(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

static void number_look(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_ask_number(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

static void number_again(const posting_ask_run *run, posting_ask_unclear *item) {
    posting_ask_why_no(run, item, RESOLVE_WORDS_NO_ONLY_NUMBER, POSTING_REASON_BAD_TRANSITION);
}

static void number_gone(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->words.next == RESOLVE_WORDS_NEXT_NONE) {
        posting_ask_why_no(run, item, RESOLVE_WORDS_NO_NEW_TEXT, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (!posting_ask_close_on_word(run, item->record)) return;
    resolve_words_gone(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

static void settle_double(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->request.outcome != POSTING_REQUEST_NOT_ONLINE) {
        const core_str_t typed = pub_follow_typed_number_of(run->facts.pubs, item->record);
        resolve_words_two_online(&item->buf, item->record->pub_id, typed);
        if (item->request.outcome == 0) posting_ask_answer_settled(run, item);
        else posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
        return;
    }
    if (!posting_ask_close_on_word(run, item->record)) return;
    resolve_words_old_gone(&item->buf);
    posting_ask_answer_settled(run, item);
}

static pub_follow_left left_of(const posting_ask_run *run, const posting_ask_unclear *item) {
    return (pub_follow_left){.facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content},
                          .entry = item->entry, .record = item->record};
}

static void say_left(const posting_ask_run *run, posting_ask_unclear *item, const pub_follow_left *left) {
    const change_held_facts held = posting_ask_held_facts(run);
    if (item->request.outcome != 0) posting_view_buf_cstr(&item->buf, left == NULL ? "Nothing changed." : "Nothing changed. ");
    if (left == NULL) resolve_case_put_held(&held, item->record, &item->buf);
    else if (!resolve_case_put_not_found(&item->buf, &held, item->record, pub_follow_left_spares_new(left))) pub_follow_left_say(&item->buf, left);
    if (item->request.outcome == 0) posting_ask_answer_settled(run, item);
    else posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
}

static void close_left(const posting_ask_run *run, posting_ask_unclear *item) {
    if (!posting_ask_close_on_word(run, item->record)) return;
    if (pub_follow_newer_is_out(run->facts.follow, run->facts.pubs, item->record)) resolve_words_old_gone(&item->buf);
    else resolve_words_deleted(&item->buf, posting_content_waits_only_for(run->facts.content, item->record->pub_id));
    posting_ask_answer_settled(run, item);
}

static bool settle_held(const posting_ask_run *run, posting_ask_unclear *item) {
    const change_held_facts held = posting_ask_held_facts(run);
    if (!resolve_case_is_held(&held, item->record)) return false;
    if (item->request.outcome == POSTING_REQUEST_NOT_ONLINE) close_left(run, item);
    else say_left(run, item, NULL);
    return true;
}

static void settle_left_there(const posting_ask_run *run, posting_ask_unclear *item) {
    const pub_follow_left left = left_of(run, item);
    if (item->request.outcome != POSTING_REQUEST_NOT_ONLINE || !pub_follow_left_takes_word(&left)) {
        say_left(run, item, &left);
        return;
    }
    close_left(run, item);
}

static void settle_number(const posting_ask_run *run, posting_ask_unclear *item) {
    static const posting_ask_settle_fn SETTLE[] = {number_look, settle_online, number_again, number_gone};
    uint32_t outcome = (uint32_t)item->request.outcome;
    if (item->words.is_withdrawn != 0) posting_ask_why_no(run, item, RESOLVE_WORDS_NO_WITHDRAWN_LIVE,
                                                          POSTING_REASON_BAD_TRANSITION);
    else if (outcome < sizeof SETTLE / sizeof SETTLE[0]) SETTLE[outcome](run, item);
}

static bool time_is_over(const posting_ask_run *run, posting_ask_unclear *item, const approval_words_post *post) {
    posting_when_answer *answer = &run->scratch->when_answer;
    resolve_case_clock clock = {.event_id = post->event_id, .missed_limit = schedule_missed_limit(run->facts.schedule)};
    *answer = (posting_when_answer){.due = item->words.due, .now_utc = item->words.now_utc,
                                    .start = schedule_choice_moment(run->facts.rules, approval_words_start(post))};
    return resolve_case_time_over(&item->buf, &item->words, &clock, answer);
}

static bool emit_again(const posting_ask_run *run, const publications_record *record) {
    const editorial_pub_due_wanted wanted = resolve_case_due_again(record);
    return posting_ask_emit_pub_due_wanted(run->out, &wanted);
}

static bool may_go_again(const posting_ask_run *run, posting_ask_unclear *item) {
    approval_words_post post = posting_ask_words_post_of(&run->facts, item->entry);
    uint8_t least = 0u;
    if (!approval_words_may_plan(&post, &run->scratch->gate.approval)) {
        post = posting_ask_judge(run, item->entry)->post;
        post.for_send = item->entry->state == EDITORIAL_POST_APPROVED_STATE || item->entry->state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
        (void)approval_words_refuse(&item->buf, &post, "Not sent again: ", &run->scratch->gate.approval);
        resolve_words_give_up(&item->buf);
        refuse_with_look(run, item, POSTING_REASON_APPROVAL_REFUSED);
        return false;
    }
    if (need_words_pictures_missing(run->facts.content, item->entry, &least)) {
        posting_ask_refuse_pictures(run, item->entry->post_id);
        return false;
    }
    if (!time_is_over(run, item, &post)) return true;
    refuse_with_look(run, item, POSTING_REASON_TIME_REFUSED);
    return false;
}

static void settle_again(const posting_ask_run *run, posting_ask_unclear *item) {
    const goes_out_plan plan = {.post_id = item->entry->post_id, .due_utc = item->record->due_utc,
                                .channel = item->record->channel};
    resolve_words_no why = resolve_case_no_second_send(&item->words, item->record->mode);
    if (why != RESOLVE_WORDS_NO_CLEAR) {
        posting_ask_why_no(run, item, why, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (!may_go_again(run, item) || !emit_again(run, item->record)) return;
    item->words.promise = posting_ask_promise_of(run, &plan, true);
    if (item->words.promise == NULL) item->buf.overflow = true;
    resolve_words_again(&item->buf, &item->words);
    item->words.promise = NULL;
    posting_ask_answer_settled(run, item);
}

static void fill_case(const posting_ask_run *run, posting_ask_unclear *item) {
    const publications_record *record = item->record;
    const posting_when_moment due = schedule_choice_moment(run->facts.rules, record->due_utc);
    resolve_case_init_words(record, run->now_us / 1000000, &due, &item->words);
    item->words.event = &run->scratch->event;
    item->words.person = run->call->ticket.person;
    item->service = resolve_case_channel(run->facts.content, record, &item->words);
    sent_words_read(run->facts.content, record->pub_id, &run->scratch->event);
    if (item->entry == NULL) return;
    item->words.place = posting_ask_place_of(&run->facts, item->entry);
    item->words.text = posts_text_of(run->facts.posts, item->entry->post_id);
    resolve_case_note_post(&(resolve_case_sources){.content = run->facts.content, .approval = &run->scratch->gate.approval}, record, item->entry,
                           &item->words);
    item->words.place_changed = schedule_choice_moment(run->facts.rules, sent_place_changed_utc(item->words.is_moved, &run->scratch->gate.approval));
    item->words.is_typed = record->due_utc == 0 && pub_follow_number_is_typed(run->facts.pubs, record) ? 1u : 0u;
    item->words.may_edit = (item->words.is_newer | item->words.is_withdrawn) == 0u ? posting_ask_may_edit_flag(run, item->entry) : 0u;
}

static void refuse_the_rest(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->words.is_typed != 0) resolve_words_typed_kept(&item->buf, item->words.number);
    else resolve_words_refuse(&item->buf, RESOLVE_WORDS_NO_REFUSED);
    refuse_with_look(run, item, POSTING_REASON_BAD_TRANSITION);
}

static void settle_refused(const posting_ask_run *run, posting_ask_unclear *item) {
    item->words.is_refused = 1u;
    item->words.is_changed = resolve_case_is_changed(run->facts.content, item->record->post_id, &run->scratch->gate.approval);
    if (item->words.is_typed != 0) item->words.number = pub_follow_typed_number_of(run->facts.pubs, item->record);
    if (item->request.outcome == POSTING_REQUEST_LOOK) settle_look(run, item);
    else if (item->request.outcome == POSTING_REQUEST_ONLINE) settle_online(run, item);
    else refuse_the_rest(run, item);
}

static void settle_unsent(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->request.outcome == POSTING_REQUEST_ONLINE) {
        settle_online(run, item);
    } else if (item->request.outcome == POSTING_REQUEST_LOOK) {
        item->words.is_old_out = posting_out_way_is_free(run->facts.content, item->record->post_id) ? 0u : 1u;
        resolve_words_ask_unsent(&item->buf, &item->words);
        posting_ask_answer_settled(run, item);
    } else {
        posting_ask_why_no(run, item, RESOLVE_WORDS_NO_UNSENT, POSTING_REASON_BAD_TRANSITION);
    }
}

static void settle_unclear(const posting_ask_run *run, posting_ask_unclear *item) {
    static const posting_ask_settle_fn SETTLE[] = {settle_look, settle_online, settle_again, settle_left};
    uint32_t outcome = (uint32_t)item->request.outcome;
    if (item->record->state == EDITORIAL_PUB_UNKNOWN_STATE && item->record->mode == EDITORIAL_MODE_API) {
        posting_ask_why_no(run, item, RESOLVE_WORDS_NO_LOOKING, POSTING_REASON_BAD_TRANSITION);
    } else if (outcome < sizeof SETTLE / sizeof SETTLE[0]) {
        SETTLE[outcome](run, item);
    }
}

static void settle_by_state(const posting_ask_run *run, posting_ask_unclear *item, bool is_refused) {
    if (is_refused) settle_refused(run, item);
    else if (item->record->state == EDITORIAL_PUB_FAILED_STATE) settle_unsent(run, item);
    else if (item->record->state == EDITORIAL_PUB_LIVE_STATE) settle_number(run, item);
    else settle_unclear(run, item);
}

static bool takes_the_hand(const posting_ask_unclear *item, const pub_follow_left *left) {
    if (pub_follow_left_to_the_hand(left)) return true;
    return item->request.outcome == POSTING_REQUEST_NOT_ONLINE && pub_follow_left_only_a_hand(left);
}

static void settle(const posting_ask_run *run, posting_ask_unclear *item) {
    fill_case(run, item);
    if (settle_held(run, item)) return;
    const pub_follow_left left = left_of(run, item);
    const bool is_refused = pub_follow_left_unchanged(&left);
    const bool is_told = is_refused | pub_follow_left_unsent(&left);
    const bool lacks_number = (item->words.can_edit | item->words.can_delete) != 0u && pub_follow_left_unnumbered(&left);
    if (pub_follow_left_beside_new(&left)) {
        settle_double(run, item);
    } else if (!is_refused && takes_the_hand(item, &left)) {
        settle_left_there(run, item);
    } else if (!is_told && !pub_follow_is_unclear(run->facts.follow, item->record) && !lacks_number) {
        posting_ask_settle_clear(run, item, pub_follow_left_why_clear(&left));
    } else if (run->now_us < 0) {
        posting_ask_why_no(run, item, RESOLVE_WORDS_NO_CLOCK, POSTING_REASON_TIME_REFUSED);
    } else {
        settle_by_state(run, item, is_refused);
    }
}

static bool read_request(const posting_ask_run *run, posting_request_resolve *request) {
    if (!posting_request_read_resolve(run->reader, request)) return false;
    return request->url.len == 0 || channels_address_valid(request->url.ptr, request->url.len);
}

void posting_ask_do_resolve(const posting_ask_run *run) {
    posting_ask_unclear item = {.buf = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail}};
    if (!read_request(run, &item.request)) {
        resolve_words_refuse(&item.buf, RESOLVE_WORDS_NO_ARGS);
        posting_ask_refuse_saying(run, NULL, POSTING_REASON_BAD_ARGS, &item.buf);
        return;
    }
    item.record = publications_by_id(run->facts.pubs, item.request.pub_id);
    if (item.record == NULL) {
        posting_view_buf_cstr(&item.buf, "Not found: no publication with that pub_id. Call waiting for the ones that need a person.");
        posting_ask_refuse_saying(run, NULL, POSTING_REASON_BAD_ARGS, &item.buf);
        return;
    }
    item.entry = posts_find(run->facts.posts, item.record->post_id);
    settle(run, &item);
}

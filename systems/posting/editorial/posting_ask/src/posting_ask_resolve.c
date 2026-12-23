#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/resolve_number/resolve_number.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

_Static_assert(MESSAGE_NUMBER_MAX == CHANNELS_CALL_REF_MAX, "a kept number fits into a call to the channel");

typedef struct posting_ask_unclear {
    const publications_record *record;
    const posts_entry *entry;
    posting_request_resolve request;
    resolve_words_case words;
    posting_view_buf buf;
    message_number number;
    const publications_record *owner;
    uint8_t service;
    uint8_t is_match;
    uint8_t is_kept;
    uint8_t reserved[5];
} posting_ask_unclear;

typedef void (*posting_ask_settle_fn)(const posting_ask_run *run, posting_ask_unclear *item);

static posting_view_buf resolve_buf(const posting_ask_run *run) {
    return (posting_view_buf){.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
}

static void refuse_with_look(const posting_ask_run *run, posting_ask_unclear *item, uint8_t reason) {
    posting_view_buf_cstr(&item->buf, " ");
    resolve_words_look(&item->buf, &item->words);
    posting_ask_refuse_saying(run, item->record->post_id, reason, &item->buf);
}

static bool put_owner(const posting_ask_run *run, posting_ask_unclear *item) {
    const posts_entry *entry = item->owner == NULL ? NULL : posts_find(run->facts.posts, item->owner->post_id);
    if (entry == NULL) return false;
    const approval_words_post post = posting_ask_words_post(run, entry);
    const posting_when_place place = posting_ask_place_of(&run->facts, entry);
    const posting_when_moment start = schedule_choice_moment(run->facts.rules, approval_words_start(&post));
    resolve_words_taken(&item->buf, entry->post_id, &place, &start);
    return true;
}

static void refuse_why(const posting_ask_run *run, posting_ask_unclear *item, resolve_words_no why, uint8_t reason) {
    if (why != RESOLVE_WORDS_NO_TAKEN || !put_owner(run, item)) resolve_words_refuse(&item->buf, why);
    refuse_with_look(run, item, reason);
}

static void answer_settled(const posting_ask_run *run, const posting_ask_unclear *item) {
    posting_ask_answer_spec spec = {.post_id = item->record->post_id, .revision = item->record->revision,
                                    .count = item->record->channel, .outcome = POSTING_OUTCOME_OK,
                                    .audit_outcome = POSTING_AUDIT_ALLOWED, .tail = item->buf.data};
    if (item->buf.overflow || !posting_values_narrow_u16(item->buf.used, &spec.tail_bytes)) spec.tail_bytes = 0u;
    posting_ask_emit_reply(run, &spec);
}

static void settle_look(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_ask(&item->buf, &item->words);
    answer_settled(run, item);
}

static void settle_left(const posting_ask_run *run, posting_ask_unclear *item) {
    editorial_pub_failed_report report = {.person = run->call->ticket.person, .channel = item->record->channel,
                                          .actor = EDITORIAL_PUB_ACTOR_PERSON, .sender = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(report.pub_id, item->record->pub_id, EDITORIAL_ID_BYTES);
    if (!posting_ask_emit_pub_failed(run->out, &report)) return;
    resolve_words_left(&item->buf, &item->words);
    answer_settled(run, item);
}

static message_number_service service_of(uint8_t service) {
    if (service == CHANNELS_SERVICE_BOT) return MESSAGE_NUMBER_BOT;
    if (service == CHANNELS_SERVICE_SOCIAL_FEED) return MESSAGE_NUMBER_FEED;
    if (service == CHANNELS_SERVICE_PHOTO_NET) return MESSAGE_NUMBER_PHOTO;
    return service == CHANNELS_SERVICE_BUSINESS ? MESSAGE_NUMBER_BUSINESS : MESSAGE_NUMBER_NONE;
}

static bool keeps_found(posting_ask_unclear *item) {
    const core_str_t given = item->request.message;
    if (item->is_match == 0) return false;
    if (given.len > 0 && !core_str_eq(given, item->words.number)) return false;
    return message_number_keep(item->words.number, &item->number);
}

static resolve_words_no name_number(const posting_ask_run *run, posting_ask_unclear *item) {
    const publications_record *record = item->record;
    core_str_t known = {NULL, 0};
    resolve_number_wish wish = {.given = {item->request.message, item->request.url}};
    resolve_words_no why;
    wish.is_corrected = item->words.is_refused & item->words.is_typed;
    (void)sent_place_of(&(sent_place_source){.content = run->facts.content}, record, service_of(item->service), &wish.place);
    if (item->words.is_edit != 0) known = pub_follow_number_before(run->facts.pubs, record);
    why = item->words.is_edit != 0 ? resolve_number_of_edit(&wish, known, &item->number) : resolve_number_of_send(&wish, &item->number);
    if (why == RESOLVE_WORDS_NO_CLEAR && message_number_same(message_number_text(&item->number), known, true)) item->is_kept = 1u;
    return why;
}

static resolve_words_no read_number(const posting_ask_run *run, posting_ask_unclear *item) {
    const resolve_words_no why = keeps_found(item) ? RESOLVE_WORDS_NO_CLEAR : name_number(run, item);
    if (why != RESOLVE_WORDS_NO_CLEAR || item->is_kept != 0) return why;
    item->owner = pub_follow_number_owner(run->facts.follow, run->facts.pubs, item->record, message_number_text(&item->number));
    return item->owner == NULL ? why : RESOLVE_WORDS_NO_TAKEN;
}

static resolve_words_no choose_number(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_no why = read_number(run, item);
    if (why == RESOLVE_WORDS_NO_CLEAR && item->record->state == EDITORIAL_PUB_LIVE_STATE && message_number_text(&item->number).len == 0) {
        why = RESOLVE_WORDS_NO_ONLY_NUMBER;
    }
    item->words.number = message_number_shown(message_number_text(&item->number));
    return why;
}

static bool emit_online(const posting_ask_run *run, const posting_ask_unclear *item) {
    core_str_t number = message_number_text(&item->number);
    core_str_t url = item->request.url;
    editorial_pub_live_report report = {.live_utc = item->words.now_utc, .person = run->call->ticket.person,
                                        .channel = item->record->channel, .actor = EDITORIAL_PUB_ACTOR_PERSON,
                                        .sender = EDITORIAL_PUB_ACTOR_PERSON};
    unsigned char *tail;
    memcpy(report.pub_id, item->record->pub_id, EDITORIAL_ID_BYTES);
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
    resolve_words_no why = choose_number(run, item);
    if (why != RESOLVE_WORDS_NO_CLEAR) {
        refuse_why(run, item, why, POSTING_REASON_BAD_ARGS);
        return;
    }
    if (!emit_online(run, item)) return;
    resolve_words_online(&item->buf, &item->words);
    answer_settled(run, item);
}

static void number_look(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_ask_number(&item->buf, &item->words);
    answer_settled(run, item);
}

static void number_again(const posting_ask_run *run, posting_ask_unclear *item) {
    refuse_why(run, item, RESOLVE_WORDS_NO_ONLY_NUMBER, POSTING_REASON_BAD_TRANSITION);
}

static void number_gone(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->words.next == RESOLVE_WORDS_NEXT_NONE) {
        refuse_why(run, item, RESOLVE_WORDS_NO_NEW_TEXT, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (!posting_ask_close_on_word(run, item->record)) return;
    resolve_words_gone(&item->buf, &item->words);
    answer_settled(run, item);
}

static void settle_double(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->request.outcome != POSTING_REQUEST_NOT_ONLINE) {
        const core_str_t typed = pub_follow_typed_number_of(run->facts.pubs, item->record);
        resolve_words_two_online(&item->buf, item->record->pub_id, typed);
        if (item->request.outcome == 0) answer_settled(run, item);
        else posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
        return;
    }
    if (!posting_ask_close_on_word(run, item->record)) return;
    resolve_words_old_gone(&item->buf);
    answer_settled(run, item);
}

static pub_follow_left left_of(const posting_ask_run *run, const posting_ask_unclear *item) {
    return (pub_follow_left){.facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content},
                          .entry = item->entry, .record = item->record};
}

static void settle_left_there(const posting_ask_run *run, posting_ask_unclear *item) {
    const pub_follow_left left = left_of(run, item);
    if (item->request.outcome != POSTING_REQUEST_NOT_ONLINE || !pub_follow_left_spares_new(&left)) {
        if (item->request.outcome != 0) posting_view_buf_cstr(&item->buf, "Nothing changed. ");
        pub_follow_left_say(&item->buf, &left);
        if (item->request.outcome == 0) answer_settled(run, item);
        else posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
        return;
    }
    if (!posting_ask_close_on_word(run, item->record)) return;
    if (pub_follow_newer_is_out(left.facts.follow, left.facts.pubs, left.record)) resolve_words_old_gone(&item->buf);
    else resolve_words_deleted(&item->buf);
    answer_settled(run, item);
}

static void settle_number(const posting_ask_run *run, posting_ask_unclear *item) {
    static const posting_ask_settle_fn SETTLE[] = {number_look, settle_online, number_again, number_gone};
    uint32_t outcome = (uint32_t)item->request.outcome;
    if (item->words.is_withdrawn != 0) refuse_why(run, item, RESOLVE_WORDS_NO_WITHDRAWN_LIVE, POSTING_REASON_BAD_TRANSITION);
    else if (outcome < sizeof SETTLE / sizeof SETTLE[0]) SETTLE[outcome](run, item);
}

static void match_look(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_ask_match(&item->buf, &item->words);
    if (item->request.outcome == POSTING_REQUEST_LOOK) answer_settled(run, item);
    else posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
}

static void match_gone(const posting_ask_run *run, posting_ask_unclear *item) {
    if (resolve_case_new_text_waits(item->entry, item->record) && !posting_ask_leave_to_person(run, item->record, EDITORIAL_FOLLOW_ALERT_CHANGED)) return;
    if (!posting_ask_close_on_word(run, item->record)) return;
    resolve_words_no_match(&item->buf, &item->words);
    answer_settled(run, item);
}

static bool says_online(const posting_ask_unclear *item) {
    if (item->request.outcome != POSTING_REQUEST_ONLINE || item->words.is_withdrawn != 0) return false;
    return item->request.message.len > 0 || item->request.url.len == 0;
}

static void settle_match(const posting_ask_run *run, posting_ask_unclear *item) {
    item->is_match = 1u;
    item->words.number = message_number_shown(publications_remote_id(run->facts.pubs, item->record));
    item->words.is_behind = resolve_case_is_behind(item->entry, item->record) ? 1u : 0u;
    if (item->request.outcome == POSTING_REQUEST_NOT_ONLINE) {
        match_gone(run, item);
    } else if (says_online(item)) {
        settle_online(run, item);
    } else {
        match_look(run, item);
    }
}

static bool time_is_over(const posting_ask_run *run, posting_ask_unclear *item, const approval_words_post *post) {
    posting_when_answer *answer = &run->scratch->when_answer;
    *answer = (posting_when_answer){.due = item->words.due, .now_utc = item->words.now_utc,
                                    .start = schedule_choice_moment(run->facts.rules, approval_words_start(post))};
    if (!posting_phase_never_starts(post->event_id) && answer->now_utc > answer->start.utc) {
        answer->outcome = POSTING_WHEN_AFTER_START;
        posting_when_say(&item->buf, &item->words.place, answer);
        resolve_words_close_first(&item->buf);
        return true;
    }
    if (!posting_when_say_late(&item->buf, answer, schedule_missed_limit(run->facts.schedule))) return false;
    resolve_words_give_up(&item->buf);
    return true;
}

static bool emit_again(const posting_ask_run *run, const publications_record *record) {
    editorial_pub_due_wanted wanted = {.due_utc = record->due_utc, .revision = record->revision, .channel = record->channel,
                                       .mode = record->mode, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(wanted.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(wanted.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_pub_due_wanted(run->out, &wanted);
}

static bool may_go_again(const posting_ask_run *run, posting_ask_unclear *item) {
    approval_words_post post = posting_ask_words_post(run, item->entry);
    uint8_t least = 0u;
    if (!approval_words_may_plan(&post, &run->scratch->approval)) {
        (void)posting_ask_put_approval(run, item->entry, "Not sent again: ", &item->buf);
        resolve_words_give_up(&item->buf);
        refuse_with_look(run, item, POSTING_REASON_APPROVAL_REFUSED);
        return false;
    }
    if (posting_ask_pictures_missing(&run->facts, item->entry, &least)) {
        posting_ask_refuse_pictures(run, item->entry->post_id);
        return false;
    }
    if (!time_is_over(run, item, &post)) return true;
    refuse_with_look(run, item, POSTING_REASON_TIME_REFUSED);
    return false;
}

static void settle_again(const posting_ask_run *run, posting_ask_unclear *item) {
    resolve_words_no why = resolve_case_no_second_send(&item->words, item->record->mode);
    if (why != RESOLVE_WORDS_NO_CLEAR) {
        refuse_why(run, item, why, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (!may_go_again(run, item) || !emit_again(run, item->record)) return;
    resolve_words_again(&item->buf, &item->words);
    answer_settled(run, item);
}

static void fill_channel(const posting_ask_run *run, posting_ask_unclear *item) {
    posting_content_channel channel;
    if (!posting_content_channel_of(run->facts.content, item->record->channel, &channel) || channel.has_desc == 0) return;
    item->service = channel.desc.service;
    if (item->record->mode != EDITORIAL_MODE_API) return;
    item->words.can_edit = (channel.desc.flags & EDITORIAL_CHAN_CAN_EDIT) != 0 ? 1u : 0u;
    item->words.can_delete = (channel.desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 ? 1u : 0u;
}

static uint8_t has_begun(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval *found = &run->scratch->approval;
    return posting_content_approval_of(run->facts.content, post_id, found) && found->phase != POSTING_PHASE_AHEAD ? 1u : 0u;
}

static void fill_case(const posting_ask_run *run, posting_ask_unclear *item) {
    const publications_record *record = item->record;
    item->words = (resolve_words_case){.pub_id = record->pub_id, .place = {.channel = record->channel},
                                       .due = schedule_choice_moment(run->facts.rules, record->due_utc),
                                       .now_utc = run->now_us / 1000000, .is_edit = record->due_utc == 0 ? 1u : 0u,
                                       .is_withdrawn = 1u, .is_newer = 1u, .event = &run->scratch->event};
    fill_channel(run, item);
    sent_words_read(run->facts.content, record->pub_id, &run->scratch->event);
    if (item->entry == NULL) return;
    item->words.place = posting_ask_place_of(&run->facts, item->entry);
    item->words.text = posts_text_of(run->facts.posts, item->entry->post_id);
    item->words.next = resolve_case_next_step(item->entry);
    item->words.is_begun = has_begun(run, item->entry->post_id);
    item->words.is_moved = sent_place_stands(&(sent_place_source){.content = run->facts.content}, record);
    item->words.place_changed = schedule_choice_moment(run->facts.rules, sent_place_changed_utc(item->words.is_moved, &run->scratch->approval));
    item->words.is_typed = record->due_utc == 0 && pub_follow_number_is_typed(run->facts.pubs, record) ? 1u : 0u;
    item->words.is_newer = item->entry->revision != record->revision ? 1u : 0u;
    item->words.is_withdrawn = item->entry->state == EDITORIAL_POST_WITHDRAWN_STATE ? 1u : 0u;
    item->words.may_edit = (item->words.is_newer | item->words.is_withdrawn) == 0u && posting_ask_edit_is_open(run, item->entry) ? 1u : 0u;
}

static void refuse_the_rest(const posting_ask_run *run, posting_ask_unclear *item) {
    if (item->words.is_typed != 0) resolve_words_typed_kept(&item->buf, item->words.number);
    else resolve_words_refuse(&item->buf, RESOLVE_WORDS_NO_REFUSED);
    refuse_with_look(run, item, POSTING_REASON_BAD_TRANSITION);
}

static void settle_refused(const posting_ask_run *run, posting_ask_unclear *item) {
    posting_content_approval *found = &run->scratch->approval;
    item->words.is_refused = 1u;
    item->words.is_changed = posting_content_approval_of(run->facts.content, item->record->post_id, found) &&
                             (found->edit_why == POSTING_APPROVAL_OK || found->edit_why == POSTING_APPROVAL_EVENT_OVER) ? 0u : 1u;
    if (item->words.is_typed != 0) item->words.number = pub_follow_typed_number_of(run->facts.pubs, item->record);
    if (item->request.outcome == POSTING_REQUEST_LOOK) settle_look(run, item);
    else if (item->request.outcome == POSTING_REQUEST_ONLINE) settle_online(run, item);
    else refuse_the_rest(run, item);
}

static void settle_unclear(const posting_ask_run *run, posting_ask_unclear *item) {
    static const posting_ask_settle_fn SETTLE[] = {settle_look, settle_online, settle_again, settle_left};
    uint32_t outcome = (uint32_t)item->request.outcome;
    if (item->record->state == EDITORIAL_PUB_UNKNOWN_STATE && item->record->mode == EDITORIAL_MODE_API) {
        refuse_why(run, item, RESOLVE_WORDS_NO_LOOKING, POSTING_REASON_BAD_TRANSITION);
    } else if (outcome < sizeof SETTLE / sizeof SETTLE[0]) {
        SETTLE[outcome](run, item);
    }
}

static void settle_by_state(const posting_ask_run *run, posting_ask_unclear *item, bool is_refused) {
    if (is_refused) settle_refused(run, item);
    else if (item->record->state == EDITORIAL_PUB_LIVE_STATE) settle_number(run, item);
    else settle_unclear(run, item);
}

static resolve_words_no why_not_unclear(const publications_record *record) {
    const bool is_open = record->state == EDITORIAL_PUB_DUE_STATE || record->state == EDITORIAL_PUB_IN_FLIGHT_STATE;
    return is_open ? RESOLVE_WORDS_NO_OPEN : RESOLVE_WORDS_NO_CLEAR;
}

static bool newer_text_waits(const posting_ask_unclear *item) {
    if (item->words.is_newer == 0 || item->entry == NULL) return false;
    return item->entry->state == EDITORIAL_POST_DRAFT || item->entry->state == EDITORIAL_POST_APPROVED_STATE ||
           item->entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static resolve_words_fit fit_of(const posting_ask_run *run, const posting_ask_unclear *item) {
    posting_content_approval *found = &run->scratch->approval;
    if (newer_text_waits(item)) return RESOLVE_WORDS_FIT_NEWER;
    if (posting_content_button_moved(run->facts.content, item->record->post_id)) {
        return item->words.can_edit != 0 ? RESOLVE_WORDS_FIT_OLD_ADDRESS : RESOLVE_WORDS_FIT_OLD_BY_HAND;
    }
    if (item->request.outcome == POSTING_REQUEST_LOOK) return RESOLVE_WORDS_FIT_ASKED;
    if (!posting_content_approval_of(run->facts.content, item->record->post_id, found)) return RESOLVE_WORDS_FIT_NOTED;
    return found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC ? RESOLVE_WORDS_FIT_HIDDEN : RESOLVE_WORDS_FIT_NOTED;
}

static bool settle_text(const posting_ask_run *run, posting_ask_unclear *item) {
    const bool is_answer = item->request.outcome == POSTING_REQUEST_ONLINE && item->request.message.len + item->request.url.len == 0u;
    resolve_words_fit fit;
    if (item->words.is_withdrawn != 0 || !drafting_text_is_asked(run->facts.drafting, item->record->pub_id)) return false;
    if (!is_answer && item->request.outcome != POSTING_REQUEST_LOOK) return false;
    fit = fit_of(run, item);
    resolve_words_text(&item->buf, fit);
    if (is_answer && fit >= RESOLVE_WORDS_FIT_OLD_ADDRESS) {
        posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
    } else if (!is_answer || posting_ask_close(run, item->record, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS)) {
        answer_settled(run, item);
    }
    return true;
}

static bool settle_two_messages(const posting_ask_run *run, posting_ask_unclear *item, const pub_follow_left *left) {
    if (pub_follow_left_beside_new(left)) {
        settle_double(run, item);
        return true;
    }
    if (item->entry == NULL || !resolve_case_is_match(run->facts.follow, item->record)) return false;
    settle_match(run, item);
    return true;
}

static void settle(const posting_ask_run *run, posting_ask_unclear *item) {
    fill_case(run, item);
    const pub_follow_left left = left_of(run, item);
    const bool is_refused = pub_follow_left_unchanged(&left);
    const bool lacks_number = (item->words.can_edit | item->words.can_delete) != 0u && pub_follow_left_unnumbered(&left);
    if (settle_two_messages(run, item, &left)) return;
    if (!is_refused && pub_follow_left_to_the_hand(&left)) {
        settle_left_there(run, item);
    } else if (!is_refused && !pub_follow_is_unclear(run->facts.follow, item->record) && !lacks_number) {
        if (!settle_text(run, item)) refuse_why(run, item, why_not_unclear(item->record), POSTING_REASON_BAD_TRANSITION);
    } else if (run->now_us < 0) {
        refuse_why(run, item, RESOLVE_WORDS_NO_CLOCK, POSTING_REASON_TIME_REFUSED);
    } else {
        settle_by_state(run, item, is_refused);
    }
}

static bool read_request(const posting_ask_run *run, posting_request_resolve *request) {
    if (!posting_request_read_resolve(run->reader, request)) return false;
    return request->url.len == 0 || channels_address_valid(request->url.ptr, request->url.len);
}

void posting_ask_do_resolve(const posting_ask_run *run) {
    posting_ask_unclear item = {.buf = resolve_buf(run)};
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

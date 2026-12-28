#include <stddef.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/goes_out/src/goes_out_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { GOES_OUT_KEYS = 32 };

uint32_t goes_out_key_bit(uint32_t number) {
    return number == 0u || number > GOES_OUT_KEYS ? 0u : 1u << (number - 1u);
}

static bool goes_out_is_api(const goes_out_facts *facts, uint8_t channel) {
    const publications_channel *pub_channel = posting_pub_channel_of(facts->held.channels, channel);
    const posting_content_channel *content_channel = &facts->content->channels[channel - 1u];
    if (pub_channel != NULL && pub_channel->mode != EDITORIAL_MODE_API) return false;
    if (content_channel->has_desc == 0u) return false;
    return content_channel->desc.mode == EDITORIAL_MODE_API;
}

static bool has_a_book(const goes_out_facts *facts, uint8_t channel) {
    return facts->held.alerts != NULL && facts->content->channels[channel - 1u].desc.service == GOES_OUT_SERVICE_BOT;
}

goes_out_key goes_out_key_of(const goes_out_facts *facts, uint8_t channel) {
    bool is_test;
    uint32_t number;
    if (facts == NULL || facts->content == NULL) return GOES_OUT_KEY_UNKNOWN;
    if (channel == 0u || channel > EDITORIAL_CHANNELS_MAX || !goes_out_is_api(facts, channel)) {
        return GOES_OUT_KEY_NOT_NEEDED;
    }
    if (!has_a_book(facts, channel)) return GOES_OUT_KEY_UNKNOWN;
    is_test = posting_route_account_of(&facts->content->places, channel) == POSTING_ROUTE_ACCOUNT_TEST;
    number = is_test ? POSTING_KEYS_TELEGRAM_BOT_TEST : POSTING_KEYS_TELEGRAM_BOT_LIVE;
    switch (posting_alerts_key_of(facts->held.alerts, number)) {
    case POSTING_ALERTS_KEY_THERE: return GOES_OUT_KEY_THERE;
    case POSTING_ALERTS_KEY_MISSING: return GOES_OUT_KEY_MISSING;
    default: return GOES_OUT_KEY_UNKNOWN;
    }
}

uint32_t goes_out_keys_gone(const posting_alerts_state *alerts) {
    uint32_t mask = 0u;
    if (alerts == NULL) return 0u;
    if (posting_alerts_key_of(alerts, POSTING_KEYS_TELEGRAM_BOT_TEST) == POSTING_ALERTS_KEY_MISSING) {
        mask |= goes_out_key_bit(POSTING_KEYS_TELEGRAM_BOT_TEST);
    }
    if (posting_alerts_key_of(alerts, POSTING_KEYS_TELEGRAM_BOT_LIVE) == POSTING_ALERTS_KEY_MISSING) {
        mask |= goes_out_key_bit(POSTING_KEYS_TELEGRAM_BOT_LIVE);
    }
    return mask;
}

change_held_why goes_out_key_over_pause(const goes_out_facts *facts, uint8_t channel, change_held_why why) {
    if (why != CHANGE_HELD_PAUSED || goes_out_key_of(facts, channel) != GOES_OUT_KEY_MISSING) return why;
    return CHANGE_HELD_NO_KEY;
}

bool goes_out_only_lacks_key(const goes_out_facts *facts, uint8_t channel) {
    const change_held_why why = facts->content == NULL ? CHANGE_HELD_OFF : change_held_by_channel(&facts->held, channel);
    return (why == CHANGE_HELD_NOT || why == CHANGE_HELD_PAUSED) && goes_out_key_of(facts, channel) == GOES_OUT_KEY_MISSING;
}

goes_out_say goes_out_promise(const goes_out_facts *facts, const goes_out_plan *plan) {
    const goes_out_why why = goes_out_as_things_stand(facts, plan);
    const goes_out_key key = goes_out_key_of(facts, plan->channel);
    if (why != GOES_OUT_BY_ITSELF && why != GOES_OUT_LATER) return GOES_OUT_SAY_NOT;
    if (key == GOES_OUT_KEY_MISSING) return GOES_OUT_SAY_NOT;
    return key == GOES_OUT_KEY_UNKNOWN ? GOES_OUT_SAY_PLANNED : GOES_OUT_SAY_GOES;
}

static int64_t moment_of(const goes_out_facts *facts, const goes_out_plan *plan) {
    return plan->due_utc > facts->held.now_utc ? plan->due_utc : facts->held.now_utc;
}

int64_t goes_out_pause_end(const goes_out_facts *facts, const goes_out_plan *plan) {
    const int64_t moment_utc = moment_of(facts, plan);
    const uint64_t left_s = posting_stops_pause_left_s(&facts->held.alerts->stops, plan->channel, moment_utc);
    if (left_s == 0u) return 0;
    return left_s < (uint64_t)(INT64_MAX - moment_utc) ? moment_utc + (int64_t)left_s : INT64_MAX;
}

static bool may_change_it(const goes_out_facts *facts, const goes_out_plan *plan, const posting_out_text *text) {
    uint16_t route_id = 0u;
    if (text->can_edit == 0u || text->is_by_person != 0u || text->is_place_away != 0u) return false;
    return !posting_content_change_has_no_place(facts->content, plan->post_id, &route_id);
}

bool goes_out_is_change(const goes_out_facts *facts, const goes_out_plan *plan) {
    const posting_out_text text = posting_out_text_of(facts->content, plan->post_id);
    return text.is_change != 0u && text.own == POSTING_OUT_OWN_OPEN && may_change_it(facts, plan, &text);
}

bool goes_out_approval_is_stale(const goes_out_facts *facts, const goes_out_plan *plan, bool *is_change) {
    posting_content_approval found;
    if (is_change != NULL) *is_change = false;
    if (facts == NULL || facts->content == NULL || plan == NULL || plan->post_id == NULL) return false;
    if (!posting_content_approval_of(facts->content, plan->post_id, &found)) return false;
    if (is_change != NULL) *is_change = found.edits_live != 0u;
    return found.edit_why != POSTING_APPROVAL_OK;
}

static goes_out_why why_by_pause(const goes_out_facts *facts, const goes_out_plan *plan, const posting_content_post *post) {
    const int64_t leaves_utc = goes_out_pause_end(facts, plan);
    const int64_t start_utc = posting_phase_start_of(post->event_id, post->event_start_utc);
    if (goes_out_is_change(facts, plan)) return GOES_OUT_LATER;
    if (posting_missed_is_late(plan->due_utc, leaves_utc, facts->held.alerts->missed_limit_s)) return GOES_OUT_PAUSED;
    return posting_missed_past_start(plan->due_utc, start_utc, leaves_utc) ? GOES_OUT_PAUSED : GOES_OUT_LATER;
}

static goes_out_why why_by_channel(const goes_out_facts *facts, const goes_out_plan *plan, const posting_content_post *post) {
    change_held_facts held = facts->held;
    held.now_utc = moment_of(facts, plan);
    switch (change_held_by_channel(&held, plan->channel)) {
    case CHANGE_HELD_DISABLED: return GOES_OUT_DISABLED;
    case CHANGE_HELD_OFF: return GOES_OUT_OFF;
    case CHANGE_HELD_STOPPED: return GOES_OUT_STOPPED;
    case CHANGE_HELD_PAUSED: return why_by_pause(facts, plan, post);
    default: return GOES_OUT_BY_ITSELF;
    }
}

static goes_out_why why_by_plan(const goes_out_facts *facts, const goes_out_plan *plan) {
    if (goes_out_is_change(facts, plan)) return GOES_OUT_BY_ITSELF;
    if (!posting_out_way_is_free(facts->content, plan->post_id)) return GOES_OUT_OLD_ONLINE;
    return plan->is_quiet != 0u ? GOES_OUT_QUIET_DAY : GOES_OUT_BY_ITSELF;
}

static bool lacks_its_key(const goes_out_facts *facts, const goes_out_plan *plan) {
    const bool is_test = posting_route_account_of(&facts->content->places, plan->channel) == POSTING_ROUTE_ACCOUNT_TEST;
    return (facts->keys_gone & goes_out_key_bit(is_test ? POSTING_KEYS_TELEGRAM_BOT_TEST : POSTING_KEYS_TELEGRAM_BOT_LIVE)) != 0u;
}

static bool lacks_a_bot_key(const goes_out_facts *facts, const goes_out_plan *plan) {
    return facts->content->channels[plan->channel - 1u].desc.service == GOES_OUT_SERVICE_BOT && lacks_its_key(facts, plan);
}

static bool is_refused_by_the_rules(const goes_out_facts *facts, const goes_out_plan *plan) {
    const posting_content_post *post = &facts->content->posts[posting_book_find_post(facts->content->posts, plan->post_id)];
    return facts->refuses != NULL && facts->refuses(facts->rules, (core_str_t){post->text, post->text_bytes}, plan->channel);
}

static goes_out_why why_by_message(const goes_out_facts *facts, const goes_out_plan *plan) {
    const posting_content_channel *channel = &facts->content->channels[plan->channel - 1u];
    const posting_content_post *post = &facts->content->posts[posting_book_find_post(facts->content->posts, plan->post_id)];
    if (is_refused_by_the_rules(facts, plan)) return GOES_OUT_NOT_ALLOWED;
    if (channel->has_desc == 0u) return GOES_OUT_BY_ITSELF;
    if (!goes_out_text_fits(&channel->desc, (core_str_t){post->text, post->text_bytes}, post->image_count > 0u)) return GOES_OUT_TOO_LONG;
    return lacks_a_bot_key(facts, plan) ? GOES_OUT_NO_KEY : GOES_OUT_BY_ITSELF;
}

static bool may_still_leave(const posting_out_text *text) {
    return text->own == POSTING_OUT_OWN_NONE || text->own == POSTING_OUT_OWN_OPEN;
}

static goes_out_why why_by_change(const goes_out_facts *facts, const goes_out_plan *plan, uint8_t edit_why, goes_out_why held) {
    const goes_out_why why = why_by_message(facts, plan);
    const posting_out_text text = posting_out_text_of(facts->content, plan->post_id);
    if (!may_still_leave(&text) || !may_change_it(facts, plan, &text)) return GOES_OUT_OLD_ONLINE;
    if (why != GOES_OUT_BY_ITSELF) return why;
    if (edit_why != POSTING_APPROVAL_OK) return GOES_OUT_NO_YES;
    return held == GOES_OUT_PAUSED ? GOES_OUT_LATER : held;
}

static goes_out_why why_by_send(const goes_out_facts *facts, const goes_out_plan *plan, uint8_t send_why, goes_out_why held) {
    goes_out_why why = why_by_plan(facts, plan);
    if (posting_content_goes_nowhere(facts->content, plan->post_id)) return GOES_OUT_NO_PLACE;
    if (why != GOES_OUT_BY_ITSELF) return why;
    if (held == GOES_OUT_PAUSED) return lacks_a_bot_key(facts, plan) ? GOES_OUT_NO_KEY : held;
    if (send_why != POSTING_APPROVAL_OK) return GOES_OUT_NO_YES;
    why = why_by_message(facts, plan);
    return why != GOES_OUT_BY_ITSELF ? why : held;
}

static bool is_held_by_channel(goes_out_why why) {
    return why != GOES_OUT_BY_ITSELF && why != GOES_OUT_PAUSED && why != GOES_OUT_LATER;
}

static goes_out_why why_by_yes(const goes_out_facts *facts, const goes_out_plan *plan, goes_out_why held) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, plan->post_id, &found)) return GOES_OUT_NO_YES;
    if (found.edits_live != 0u) return why_by_change(facts, plan, found.edit_why, held);
    return why_by_send(facts, plan, found.send_why, held);
}

static goes_out_why why_by_service(const goes_out_facts *facts, const goes_out_plan *plan, const posting_content_post *post) {
    const goes_out_why held = why_by_channel(facts, plan, post);
    const goes_out_why open = why_by_yes(facts, plan, GOES_OUT_BY_ITSELF);
    if (open == GOES_OUT_QUIET_DAY || open == GOES_OUT_TOO_LONG) return open;
    return is_held_by_channel(held) ? held : why_by_yes(facts, plan, held);
}

static goes_out_why why_by_person(const goes_out_facts *facts, const goes_out_plan *plan, uint8_t mode) {
    const goes_out_why why = why_by_plan(facts, plan);
    if (why != GOES_OUT_BY_ITSELF) return why;
    if (is_refused_by_the_rules(facts, plan)) return GOES_OUT_NOT_ALLOWED;
    return mode == EDITORIAL_MODE_DESK ? GOES_OUT_AT_THE_DESK : GOES_OUT_BY_HAND;
}

goes_out_why goes_out_as_things_stand(const goes_out_facts *facts, const goes_out_plan *plan) {
    const uint32_t slot = posting_book_find_post(facts->content->posts, plan->post_id);
    const publications_channel *channel = posting_pub_channel_of(facts->held.channels, plan->channel);
    if (slot >= POSTING_CONTENT_POSTS_CAP || plan->channel == 0u || plan->channel > EDITORIAL_CHANNELS_MAX) return GOES_OUT_BY_ITSELF;
    if (channel != NULL && (channel->mode == EDITORIAL_MODE_MANUAL || channel->mode == EDITORIAL_MODE_DESK)) {
        return why_by_person(facts, plan, channel->mode);
    }
    if (posting_out_is_handed(facts->content, plan->post_id)) return GOES_OUT_HANDED_OVER;
    return why_by_service(facts, plan, &facts->content->posts[slot]);
}

goes_out_why goes_out_when_open(const goes_out_facts *facts, const goes_out_plan *plan) {
    goes_out_facts open = *facts;
    open.keys_gone = 0u;
    if (posting_book_find_post(facts->content->posts, plan->post_id) >= POSTING_CONTENT_POSTS_CAP) return GOES_OUT_BY_ITSELF;
    if (plan->channel == 0u || plan->channel > EDITORIAL_CHANNELS_MAX) return GOES_OUT_BY_ITSELF;
    if (posting_out_is_handed(facts->content, plan->post_id)) return GOES_OUT_HANDED_OVER;
    return why_by_yes(&open, plan, GOES_OUT_BY_ITSELF);
}

bool goes_out_is_handed_over(const goes_out_facts *facts, const goes_out_plan *plan) {
    return goes_out_as_things_stand(facts, plan) == GOES_OUT_HANDED_OVER;
}

const char *goes_out_words(goes_out_why why) {
    static const char *const WORDS[GOES_OUT_WHYS] = {"",
                                                     "the channel is disabled",
                                                     "the channel is switched off",
                                                     "the channel is stopped",
                                                     "the channel has no address to post to",
                                                     "an older message of this post may still be online",
                                                     "its day was made a quiet day",
                                                     "the channel asked for a pause that ends too late for it",
                                                     "it needs a new yes",
                                                     "its text is longer than the channel takes",
                                                     "the key of the channel's bot is missing",
                                                     "somebody has to post it by hand",
                                                     "somebody has to post it at the desk",
                                                     "the channel asked for a pause",
                                                     "the club's rules do not allow its text now",
                                                     "the channel was set to be worked by hand before it left"};
    return (size_t)why < GOES_OUT_WHYS ? WORDS[why] : "";
}

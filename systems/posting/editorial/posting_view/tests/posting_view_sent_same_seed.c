#include "systems/posting/editorial/posting_view/tests/posting_view_sent_same_kit.h"

#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/alert_words/alert_words.h"

static bool sent_same_once_in(sent_same_state *state, uint32_t turns) {
    return sent_same_below(&state->random, turns) == 0u;
}

static uint8_t sent_same_pick(sent_same_state *state, uint8_t most) {
    return sent_same_byte(1u + sent_same_below(&state->random, most));
}

static uint8_t sent_same_mostly(sent_same_state *state, uint8_t usual, uint8_t most) {
    return sent_same_once_in(state, 4u) ? sent_same_pick(state, most) : usual;
}

static void sent_same_seed_channel(sent_same_state *state, uint8_t channel) {
    if (sent_same_once_in(state, 5u)) sent_same_disable_channel(state, channel);
    if (sent_same_once_in(state, 5u)) sent_same_manual_channel(state, channel);
    if (sent_same_once_in(state, 5u)) posting_alerts_note_switch(posting_view_bench_alerts(), channel, false);
    sent_same_set_place(state, channel, !sent_same_once_in(state, 4u));
}

static void sent_same_seed_follow(sent_same_state *state, uint32_t pub_slot, uint8_t channel) {
    if (sent_same_once_in(state, 6u)) sent_same_add_follow_action(state, pub_slot, channel, sent_same_pick(state, PUB_FOLLOW_STATUS_WITHDRAWN));
    if (sent_same_once_in(state, 6u)) sent_same_add_follow_mark(state, pub_slot, channel, sent_same_pick(state, PUB_FOLLOW_MARK_SEEN));
    if (sent_same_once_in(state, 6u)) {
        sent_same_content_mismatch(state, pub_slot, sent_same_pick(state, EDITORIAL_PUB_WAITS_PERSON_STATE), sent_same_pick(state, 5u));
    }
}

static void sent_same_seed_pub(sent_same_state *state, const sent_same_post_spec *post, uint32_t post_number, uint32_t revision) {
    const sent_same_pub_spec spec = {.post_number = post_number, .revision = revision,
                                     .channel = sent_same_once_in(state, 8u) ? sent_same_pick(state, SENT_SAME_CHANNELS) : post->channel,
                                     .pub_state = sent_same_mostly(state, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_WAITS_PERSON_STATE),
                                     .reason = sent_same_pick(state, EDITORIAL_WAIT_CHALLENGE)};
    const uint32_t pub_slot = sent_same_add_pub(state, &spec);
    if (pub_slot < PUBLICATIONS_CAP) sent_same_seed_follow(state, pub_slot, spec.channel);
}

static void sent_same_seed_alert(sent_same_state *state, uint32_t post_number, uint8_t channel) {
    const uint32_t pubs = posting_view_bench_pubs()->count;
    const bool of_pub = pubs != 0u && sent_same_once_in(state, 2u);
    const sent_same_alert_spec alert = {.kind = sent_same_pick(state, POSTING_ALERT_MAX), .channel = channel, .reason = 1u,
                                        .active = sent_same_once_in(state, 5u) ? 0u : 1u, .post_number = post_number,
                                        .subject_number = of_pub ? pubs - 1u : post_number, .subject_pub = of_pub ? 1u : 0u};
    sent_same_add_alert(state, &alert);
}

static void sent_same_seed_post(sent_same_state *state) {
    const uint32_t revision = 1u + sent_same_below(&state->random, 3u);
    const sent_same_post_spec post = {.post_state = sent_same_mostly(state, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_WITHDRAWN_STATE),
                                      .channel = sent_same_pick(state, SENT_SAME_CHANNELS), .event_mode = sent_same_pick(state, SENT_SAME_EVENT_NONE),
                                      .revision = revision, .wanted_revision = sent_same_below(&state->random, revision + 2u)};
    const uint32_t slot = sent_same_add_post(state, &post);
    if (slot >= POSTS_CAP) return;
    if (!sent_same_once_in(state, 5u)) sent_same_seed_pub(state, &post, slot + 1u, revision);
    for (uint32_t older = 1u; older < revision; older++) {
        if (sent_same_once_in(state, 2u)) sent_same_seed_pub(state, &post, slot + 1u, older);
    }
    if (sent_same_once_in(state, 6u)) sent_same_seed_alert(state, slot + 1u, post.channel);
    if (sent_same_once_in(state, 4u)) sent_same_add_plan(slot + 1u, post.channel, revision, sent_same_byte(sent_same_below(&state->random, 2u)));
    if (sent_same_once_in(state, 6u)) sent_same_invalidate_approval(state, slot);
}

void sent_same_seed_state(sent_same_state *state) {
    const uint32_t posts = 1u + sent_same_below(&state->random, SENT_SAME_MAX_POSTS);
    for (uint8_t channel = 1u; channel <= SENT_SAME_CHANNELS; channel++) sent_same_seed_channel(state, channel);
    if (sent_same_once_in(state, 2u)) sent_same_add_quiet_today(state);
    for (uint32_t turn = 0u; turn < posts; turn++) sent_same_seed_post(state);
    sent_same_finish_content(state);
    sent_same_part_books(state);
}

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/stand_words/stand_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

typedef struct steps_row {
    const char *prefix;
    uint8_t mark;
    uint8_t full;
    uint8_t reserved[6];
} steps_row;

static const steps_row steps_table[] = {
    {.prefix = "look at it with show, then call edit, approve it and schedule it again; or ", .mark = 2u},
    {.prefix = "look at it with show, then call edit, approve it and schedule it again; wi", .mark = 2u},
    {.prefix = "look at it with show, then approve it and schedule it again; or w", .mark = 1u},
    {.prefix = "look at it with show, then approve it and schedule it again; or r", .mark = 1u},
    {.prefix = "schedule it again with at=now or a new time; or", .mark = 2u},
    {.prefix = "schedule it again with at=now or a new time; wi", .mark = 2u},
    {.prefix = "look at it with show, then withdraw it, call edit, approve it and schedule it again",
     .mark = 2u, .full = 1u},
    {.prefix = "look at it with show, then withdraw it, call edit, approve it and schedule it again; or o", .mark = 2u},
    {.prefix = "look at it with show, then withdraw it, whic", .mark = 2u},
    {.prefix = "withdraw it; to post it all", .mark = 2u},
    {.prefix = "withdraw it, which takes", .mark = 2u},
    {.prefix = "publish the event in the calendar first, then call show again; or", .mark = 2u},
    {.prefix = "publish the event in the calendar first, then call show again; wi", .mark = 2u},
    {.prefix = "nothing can go out for this event any more; call withdraw to close this post", .mark = 2u, .full = 1u},
    {.prefix = "nothing can go out for this event any more; call withdraw to close this post,", .mark = 2u},
    {.prefix = "the new text can not go out any more; call ", .mark = 2u},
    {.prefix = "this channel cannot change the post that is online; if its text is wrong", .mark = 2u},
    {.prefix = "this channel cannot change the post that is online; if its text is right", .mark = 2u},
    {.prefix = "the new text can not go out any more; the ", .mark = 2u},
    {.prefix = "set the channel's destination", .mark = 2u},
    {.prefix = "look at it with show, then approve it again", .mark = 1u},
    {.prefix = "put the picture into the", .mark = 2u},
    {.prefix = "look at it with show, then approve it, or", .mark = 1u},
    {.prefix = "look at it with show, then call edit and", .mark = 2u},
    {.prefix = "open the channel and look; only if the post is really gone: withdraw it, c", .mark = 2u},
    {.prefix = "open the channel and look whether it is still online; then withdraw it, c", .mark = 2u},
    {.prefix = "add a picture with edit,", .mark = 2u},
    {.prefix = "call show, it names the ", .mark = 2u},
    {.prefix = "write its text with edit", .mark = 2u},
    {.prefix = "open the channel and look; only if the post is really gone: withdraw it; ", .mark = 2u},
    {.prefix = "open the channel and look whether it is still online; then withdraw it; ", .mark = 2u},
    {.prefix = "call withdraw: the chann", .mark = 2u},
    {.prefix = "nothing, Simple says it ", .mark = 2u},
    {.prefix = "call reject; if the text", .mark = 2u},
    {.prefix = "if the old text is right, or you correct it there by hand, call reject; if the destination was changed "
               "by mistake, set it again with route_ids_set, that holds for every post that goes there: S", .mark = 2u},
    {.prefix = "if the old text is right, or you correct it there by hand, call reject; if the destination was changed "
               "by mistake, set it again with route_ids_set, that holds for every post that goes there; t", .mark = 2u},
    {.prefix = "to send the new text aft", .mark = 2u},
    {.prefix = "call reject, then edit a", .mark = 2u},
    {.prefix = "look at it with show; th", .mark = 2u},
    {.prefix = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw "
               "to", .mark = 2u},
    {.prefix = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw "
               "an", .mark = 2u},
    {.prefix = "nothing, this row ends with the event", .mark = 2u, .full = 1u},
    {.prefix = "publish it there first; then edit,", .mark = 2u},
    {.prefix = "publish it there first; then edit ", .mark = 2u},
    {.prefix = "tell the operator; it do", .mark = 2u},
    {.prefix = "call withdraw, then edit", .mark = 2u},
    {.prefix = "schedule it again with at=now or a new time, or", .mark = 2u},
    {.prefix = "if its text is wrong, correct it there by hand, or", .mark = 2u},
    {.prefix = "nothing, this row ends with the event; to", .mark = 2u},
    {.prefix = "settle the older text first, its row in waiting says how; then plan this one with schedule", .mark = 2u, .full = 1u},
    {.prefix = "call edit, then approve ", .mark = 2u},
    {.prefix = "correct the text there by hand, then call resolve with outcome \"online\"", .mark = 2u, .full = 1u},
    {.prefix = "correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it "
               "down, t", .mark = 2u},
    {.prefix = "correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it "
               "down", .mark = 2u, .full = 1u},
    {.prefix = "correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by "
               "hand, call withdraw and do what its answer says, ", .mark = 2u},
    {.prefix = "correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by "
               "hand, call withdraw and do what its answer says", .mark = 2u, .full = 1u},
    {.prefix = "if its text is wrong, correct it there by hand; t", .mark = 2u},
    {.prefix = "the old post stays online; if its text is wrong, correct it there by hand; if the d", .mark = 2u},
    {.prefix = "look at it with show, then approve it: it replaces the old text there; or c", .mark = 1u},
    {.prefix = "look at it with show, then approve it: it replaces the old text there; or,", .mark = 1u},
    {.prefix = "look at it with show, then approve it; Simple", .mark = 1u},
    {.prefix = "the old post stays online; if its text is wrong, correct it there by hand, or call withdraw to",
     .mark = 2u},
    {.prefix = "the old post stays online; if its text is wrong, correct it there by hand, or call withdraw an",
     .mark = 2u},
    {.prefix = "the old post stays online; if its text is wrong, correct it there by hand; this", .mark = 2u},
    {.prefix = "read the post: if its text is now wrong, correct it there by hand; if the d", .mark = 2u},
    {.prefix = "read the post: if its text is now wrong, correct it there by hand; this", .mark = 2u},
    {.prefix = "a new version is ready: ", .mark = 2u},
    {.prefix = "nothing, the new version", .mark = 2u},
    {.prefix = "the text was kept: call ", .mark = 2u},
    {.prefix = "look at it with show, ca", .mark = 2u},
    {.prefix = "nothing yet; when the ot", .mark = 2u},
    {.prefix = "Simple cannot change thi", .mark = 2u},
    {.prefix = "this channel cannot change a post that is online; ", .mark = 2u},
    {.prefix = "the new text is for a ne", .mark = 2u},
    {.prefix = "Simple no longer knows w", .mark = 2u},
    {.prefix = "this channel has another", .mark = 2u},
    {.prefix = "call withdraw to take it", .mark = 2u},
    {.prefix = "delete it there by hand ", .mark = 2u},
    {.prefix = "delete it there by hand,", .mark = 2u},
    {.prefix = "look first whether messa", .mark = 2u},
    {.prefix = "Simple does not delete i", .mark = 2u},
    {.prefix = "if it should not stay on", .mark = 2u},
    {.prefix = "this channel cannot dele", .mark = 2u},
    {.prefix = "remove it by hand in the", .mark = 2u},
    {.prefix = "the new text can not go out any more, because ", .mark = 2u},
};

enum { STEPS_TABLE_COUNT = sizeof steps_table / sizeof steps_table[0] };

static bool steps_seen[STEPS_TABLE_COUNT];
static posting_content_state steps_content;
static posting_parts steps_parts;
static char steps_buf[1024];
static char steps_live_out[512];
static uint8_t steps_post_id[EDITORIAL_ID_BYTES];
static uint8_t steps_event_id[EDITORIAL_ID_BYTES];
static uint8_t steps_pub_id[EDITORIAL_ID_BYTES];

static bool steps_matches(const steps_row *row, const char *todo) {
    size_t need = strlen(row->prefix);
    size_t have = strlen(todo);
    if (row->full != 0u) return have == need && memcmp(todo, row->prefix, need) == 0;
    return have >= need && memcmp(todo, row->prefix, need) == 0;
}

static void steps_mark_and_check(ctest_t *test, size_t found, const char *action, const char *todo) {
    posting_view_buf buf = {.data = steps_buf, .cap = sizeof steps_buf, .parts = &steps_parts};
    steps_seen[found] = true;
    steps_parts = (posting_parts){0};
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, "do: ", todo);
    posting_view_buf_mark_step(&buf, action);
    posting_lines_put_row_end(&buf);
    CHECK_EQ_U64(test, steps_parts.against_yes, steps_table[found].mark);
}

static void steps_check(ctest_t *test, const char *action, const char *todo) {
    uint32_t hits = 0u;
    size_t found = 0u;
    for (size_t idx = 0u; idx < STEPS_TABLE_COUNT; idx++) {
        if (!steps_matches(&steps_table[idx], todo)) continue;
        hits += 1u;
        found = idx;
    }
    if (hits != 1u) {
        CHECK_EQ_STR(test, todo, "expected_in_table");
        return;
    }
    CHECK_EQ_U64(test, hits, 1u);
    steps_mark_and_check(test, found, action, todo);
}

static void steps_seed_pub(void) {
    steps_content.pubs[0] = (posting_content_pub){.used = 1u, .revision = 1u, .channel = 1u,
                                                   .state = EDITORIAL_PUB_LIVE_STATE,
                                                   .mode = POSTING_BOOK_MODE_API, .remote_id_bytes = 2u};
    memcpy(steps_content.pubs[0].post_id, steps_post_id, EDITORIAL_ID_BYTES);
    memcpy(steps_content.pubs[0].pub_id, steps_pub_id, EDITORIAL_ID_BYTES);
    memcpy(steps_content.pubs[0].remote_id, "42", 2u);
}

static void steps_reset_event_chan(uint16_t flags, uint8_t status) {
    steps_content.events[0] = (posting_content_event){.used = 1u, .has_core = 1u, .status = status,
                                                       .start_utc = 1800864000};
    memcpy(steps_content.events[0].event_id, steps_event_id, EDITORIAL_ID_BYTES);
    steps_content.channels[0].has_desc = 1u;
    steps_content.channels[0].enabled = 1u;
    steps_content.channels[0].mode = EDITORIAL_MODE_API;
    steps_content.channels[0].desc = (editorial_channel_desc){.channel = 1u, .mode = EDITORIAL_MODE_API,
                                                              .flags = flags, .enabled = 1u};
    steps_content.places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 1u, .kind_mask = 15u,
                                                         .enabled = 1u, .lang = {'e', 'n'}, .used = 1u};
    steps_content.places.channel_route_ids[0].present = 1u;
    steps_content.places.channel_route_ids[0].channel = 1u;
    steps_content.places.channel_route_ids[0].count = 1u;
    steps_content.places.channel_route_ids[0].items[0] = (posting_route_id){
        .kind = EDITORIAL_ROUTE_ID_CHAT, .len = 3u, .value = {'1', '2', '3'}};
}

static void steps_reset_content(uint8_t post_state, bool online, uint16_t flags, uint8_t status) {
    memset(&steps_content, 0, sizeof steps_content);
    memset(steps_post_id, 0x11, EDITORIAL_ID_BYTES);
    memset(steps_event_id, 0x22, EDITORIAL_ID_BYTES);
    memset(steps_pub_id, 0x33, EDITORIAL_ID_BYTES);
    steps_content.posts[0].used = 1u;
    memcpy(steps_content.posts[0].post_id, steps_post_id, EDITORIAL_ID_BYTES);
    memcpy(steps_content.posts[0].event_id, steps_event_id, EDITORIAL_ID_BYTES);
    steps_content.posts[0].channel = 1u;
    steps_content.posts[0].revision = 2u;
    steps_content.posts[0].state = post_state;
    steps_content.posts[0].event_start_utc = 1800864000;
    steps_content.posts[0].text_bytes = 4u;
    memcpy(steps_content.posts[0].text, "Text", 4u);
    memcpy(steps_content.posts[0].lang, "en", 2u);
    steps_reset_event_chan(flags, status);
    if (online) steps_seed_pub();
}

static void steps_check_lost(ctest_t *test, uint8_t post_state) {
    lost_words_step step = lost_words_next(&steps_content, steps_post_id, post_state);
    steps_check(test, step.action, step.todo);
}

typedef struct steps_lost_spec {
    uint16_t flags;
    uint8_t post_state;
    uint8_t status;
    bool online;
    uint8_t reserved[3];
} steps_lost_spec;

static void steps_check_lost_one(ctest_t *test, steps_lost_spec spec) {
    steps_reset_content(spec.post_state, spec.online, spec.flags, spec.status);
    steps_check_lost(test, spec.post_state);
}

static void steps_walk_lost_offline(ctest_t *test) {
    uint16_t edit = EDITORIAL_CHAN_CAN_EDIT;
    uint8_t pub = POSTING_CONTENT_STATUS_PUBLISHED;
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE, pub, false, {0}});
    steps_content.posts[0].event_start_utc = 1800777600;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_DRAFT, pub, false, {0}});
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_APPROVED_STATE, pub, false, {0}});
    steps_content.posts[0].event_start_utc = 1800777600;
    steps_check_lost(test, EDITORIAL_POST_APPROVED_STATE);
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE, pub, false, {0}});
    steps_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    steps_content.places.routes[0].enabled = 0u;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE, 0u, false, {0}});
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE,
                                                 POSTING_CONTENT_STATUS_CANCELLED, false, {0}});
}

static void steps_walk_lost_online(ctest_t *test) {
    uint16_t edit = EDITORIAL_CHAN_CAN_EDIT;
    uint8_t pub = POSTING_CONTENT_STATUS_PUBLISHED;
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE, pub, true, {0}});
    steps_content.posts[0].event_start_utc = 1800777600;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_DRAFT, pub, true, {0}});
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_APPROVED_STATE, pub, true, {0}});
    steps_content.posts[0].event_start_utc = 1800777600;
    steps_check_lost(test, EDITORIAL_POST_APPROVED_STATE);
    steps_check_lost_one(test, (steps_lost_spec){edit, EDITORIAL_POST_STALE_STATE, pub, true, {0}});
    steps_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    steps_content.places.routes[0].enabled = 0u;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_check_lost_one(test, (steps_lost_spec){0u, EDITORIAL_POST_STALE_STATE, 0u, true, {0}});
    steps_check_lost_one(test, (steps_lost_spec){0u, EDITORIAL_POST_STALE_STATE,
                                                 POSTING_CONTENT_STATUS_CANCELLED, true, {0}});
    steps_check_lost_one(test, (steps_lost_spec){0u, EDITORIAL_POST_DRAFT,
                                                 POSTING_CONTENT_STATUS_CANCELLED, true, {0}});
    steps_check_lost_one(test, (steps_lost_spec){0u, EDITORIAL_POST_STALE_STATE, pub, true, {0}});
    steps_check_lost_one(test, (steps_lost_spec){0u, EDITORIAL_POST_DRAFT, pub, true, {0}});
}

static void steps_walk_lost_begun(ctest_t *test) {
    steps_reset_content(EDITORIAL_POST_STALE_STATE, true, 0u, POSTING_CONTENT_STATUS_PUBLISHED);
    steps_content.times.has_newest = 1u;
    steps_content.times.newest_us = 1800865000LL * 1000000LL;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_reset_content(EDITORIAL_POST_DRAFT, true, 0u, POSTING_CONTENT_STATUS_PUBLISHED);
    steps_content.times.has_newest = 1u;
    steps_content.times.newest_us = 1800865000LL * 1000000LL;
    steps_check_lost(test, EDITORIAL_POST_DRAFT);
}

static void steps_walk_lost_special(ctest_t *test) {
    steps_walk_lost_begun(test);
    steps_reset_content(EDITORIAL_POST_STALE_STATE, false, EDITORIAL_CHAN_CAN_EDIT, POSTING_CONTENT_STATUS_PUBLISHED);
    steps_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    steps_content.places.channel_route_ids[0].present = 0u;
    steps_content.posts[0].setup.route.place[0] = 1u;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_reset_content(EDITORIAL_POST_STALE_STATE, true, 0u, POSTING_CONTENT_STATUS_PUBLISHED);
    steps_content.posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    memset(&steps_content.places, 0, sizeof steps_content.places);
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
    steps_reset_content(EDITORIAL_POST_STALE_STATE, true, EDITORIAL_CHAN_CAN_EDIT, POSTING_CONTENT_STATUS_PUBLISHED);
    steps_content.posts[0].lost_why = POSTING_APPROVAL_OLD_CAME;
    steps_content.posts[0].approval_form = 2u;
    steps_check_lost(test, EDITORIAL_POST_STALE_STATE);
}

static void steps_walk_failed(ctest_t *test) {
    lost_words_step fstep;
    steps_reset_content(EDITORIAL_POST_SCHEDULED_STATE, false, EDITORIAL_CHAN_CAN_EDIT,
                        POSTING_CONTENT_STATUS_PUBLISHED);
    fstep = failed_words_next(&steps_content, steps_post_id, EDITORIAL_POST_SCHEDULED_STATE);
    steps_check(test, fstep.action, fstep.todo);
    steps_content.places.routes[0].enabled = 0u;
    fstep = failed_words_next(&steps_content, steps_post_id, EDITORIAL_POST_SCHEDULED_STATE);
    steps_check(test, fstep.action, fstep.todo);
    steps_reset_content(EDITORIAL_POST_SCHEDULED_STATE, true, EDITORIAL_CHAN_CAN_EDIT,
                        POSTING_CONTENT_STATUS_PUBLISHED);
    fstep = failed_words_next(&steps_content, steps_post_id, EDITORIAL_POST_SCHEDULED_STATE);
    steps_check(test, fstep.action, fstep.todo);
}

static void steps_walk_failed_need_held(ctest_t *test) {
    steps_walk_failed(test);
    for (uint8_t need = 1u; need <= NEED_WORDS_MAX; need++) {
        steps_check(test, need_words_action(need), need_words_do(need));
    }
    for (uint8_t row = 1u; row < HELD_WORDS_ROWS; row++) {
        held_words_step hstep = held_words_step_of((held_words_row)row);
        steps_check(test, hstep.action, hstep.todo);
    }
}

static void steps_walk_stand_week(ctest_t *test) {
    post_step_facts facts = {0};
    const stand_words_step *week;
    facts.value[POST_STEP_MESSAGE] = POST_STEP_MESSAGE_ONLINE;
    facts.value[POST_STEP_WANTED] = POST_STEP_WANTED_THIS;
    facts.value[POST_STEP_NUMBER] = POST_STEP_NUMBER_KNOWN;
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_YES;
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD;
    facts.value[POST_STEP_PLACE] = POST_STEP_PLACE_MOVED;
    week = stand_words_of_week(&facts);
    CHECK(test, week != NULL);
    if (week != NULL) steps_check(test, week->action, week->todo);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    facts.value[POST_STEP_PLACE] = POST_STEP_PLACE_SAME;
    week = stand_words_of_week(&facts);
    CHECK(test, week != NULL);
    if (week != NULL) steps_check(test, week->action, week->todo);
}

static void steps_walk_stand(ctest_t *test) {
    size_t count = 0u;
    const stand_words_step *rows = stand_words_rows(&count);
    for (size_t idx = 0u; idx < count; idx++) {
        steps_check(test, rows[idx].action, rows[idx].todo);
    }
    steps_walk_stand_week(test);
}

static void steps_check_live_case(ctest_t *test, const live_words_case *item, bool is_left) {
    posting_view_buf buf = {.data = steps_live_out, .cap = sizeof steps_live_out - 1u};
    const char *action;
    if (is_left) {
        live_words_left_do(&buf, item);
        action = live_words_left_action(item);
    } else {
        live_words_do(&buf, item);
        action = live_words_action(item);
    }
    steps_live_out[buf.used] = '\0';
    steps_check(test, action, steps_live_out);
}

static void steps_walk_live_reasons(ctest_t *test, uint8_t reason) {
    static const uint8_t states[3] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE,
                                      EDITORIAL_POST_STALE_STATE};
    for (uint32_t bits = 0u; bits < 64u; bits++) {
        uint32_t state_idx = bits & 3u;
        live_words_case item = {
            .number = core_str_from_cstr("42"), .reason = reason,
            .post_state = states[state_idx > 2u ? 2u : state_idx],
            .can_edit = (uint8_t)((bits >> 2) & 1u), .can_delete = (uint8_t)((bits >> 3) & 1u),
            .is_typed = (uint8_t)((bits >> 4) & 1u), .is_begun = (uint8_t)((bits >> 5) & 1u)};
        steps_check_live_case(test, &item, false);
        item.is_kept = (uint8_t)((bits >> 3) & 1u);
        item.is_ended = (uint8_t)((bits >> 4) & 1u);
        item.is_moved = (bits & 2u) != 0u ? SENT_PLACE_MOVED : SENT_PLACE_UNKNOWN;
        steps_check_live_case(test, &item, false);
    }
}

static void steps_walk_left(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE,
                                      EDITORIAL_POST_STALE_STATE};
    live_words_case apart = {.number = core_str_from_cstr("42"), .post_state = EDITORIAL_POST_STALE_STATE,
                             .can_edit = 1u, .is_apart = 1u};
    for (uint32_t bits = 0u; bits < 128u; bits++) {
        uint32_t state_idx = bits & 3u;
        live_words_case item = {
            .number = core_str_from_cstr("42"), .post_state = states[state_idx > 2u ? 2u : state_idx],
            .can_edit = (uint8_t)((bits >> 2) & 1u), .can_delete = (uint8_t)((bits >> 3) & 1u),
            .is_typed = (uint8_t)((bits >> 4) & 1u), .is_begun = (uint8_t)((bits >> 5) & 1u),
            .is_kept = (uint8_t)((bits >> 6) & 1u),
            .is_moved = (bits & 2u) != 0u ? SENT_PLACE_MOVED : SENT_PLACE_UNKNOWN};
        steps_check_live_case(test, &item, true);
    }
    steps_check_live_case(test, &apart, true);
}

static void steps_walk_live_and_left(ctest_t *test) {
    static const uint8_t reasons[5] = {POSTING_ALERT_REASON_EVENT, POSTING_ALERT_REASON_CHANGE_REFUSED,
                                       POSTING_ALERT_REASON_PLACE_MOVED, POSTING_ALERT_REASON_DELETE_REFUSED, 1u};
    for (size_t idx = 0u; idx < sizeof reasons / sizeof reasons[0]; idx++) steps_walk_live_reasons(test, reasons[idx]);
    steps_walk_left(test);
}

static void t_walk_all_word_steps(ctest_t *test) {
    uint32_t for_count = 0u;
    static char missed[128];
    size_t used = 0u;
    memset(steps_seen, 0, sizeof steps_seen);
    steps_walk_lost_offline(test);
    steps_walk_lost_online(test);
    steps_walk_lost_special(test);
    steps_walk_failed_need_held(test);
    steps_walk_stand(test);
    steps_walk_live_and_left(test);
    for (size_t idx = 0u; idx < STEPS_TABLE_COUNT; idx++) {
        if (!steps_seen[idx] && used + 6u < sizeof missed) {
            if (idx >= 10u) missed[used++] = (char)('0' + (idx / 10u));
            missed[used++] = (char)('0' + (idx % 10u));
            missed[used++] = ',';
        }
        if (steps_table[idx].mark == 1u) for_count += 1u;
    }
    missed[used] = '\0';
    CHECK_EQ_STR(test, missed, "");
    CHECK_EQ_U64(test, for_count, 7u);
}

CTEST_SUITE("posting_view_steps",
            {"walk_all_word_steps", t_walk_all_word_steps})

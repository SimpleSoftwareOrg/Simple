#include <string.h>

#include "systems/posting/editorial/approval_words/src/approval_named.h"
#include "systems/posting/editorial/approval_words/src/approval_sheet_sum.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/shared/posting_route/posting_route.h"

typedef struct sheet_place_then {
    const posting_route_ids *ids;
    const posting_content_approval *found;
    uint8_t is_test;
    uint8_t reserved[7];
} sheet_place_then;

static uint8_t sheet_why(const approval_words_post *post, const posting_content_approval *found) {
    if (posting_content_unclear_pub(post->content, post->post_id, 0u) != NULL) return POSTING_APPROVAL_UNCLEAR;
    if (found->without_number != 0) return POSTING_APPROVAL_NO_NUMBER;
    return approval_words_why(found, EDITORIAL_POST_DRAFT);
}

static void sheet_setup(approval_sheet_sum *sum, const posting_content_approval *found) {
    if (found->approve_again == 0) return;
    approval_sheet_add(sum, &found->marks, sizeof found->marks);
    approval_sheet_add(sum, &found->approved_story, sizeof found->approved_story);
    approval_sheet_add(sum, &found->place_changed_us, sizeof found->place_changed_us);
}

static approval_words_will will_in_words(approval_words_will will) {
    will.day = 0;
    will.is_missing = 0;
    memset(will.rules, 0, sizeof will.rules);
    return will;
}

static void sheet_post(approval_sheet_sum *sum, const approval_words_post *post) {
    if (post->week_sum != NULL) approval_sheet_add(sum, post->week_sum, EDITORIAL_HASH_BYTES);
    if (post->revision > 1u) approval_sheet_add(sum, &post->revision, sizeof post->revision);
    approval_sheet_add_pictures(sum, post);
    approval_named_sheet(sum, post);
}

static bool sheet_words(const approval_words_post *post, const posting_content_approval *found, uint8_t out[APPROVAL_SHEET_SUM]) {
    approval_sheet_sum sum = {.bytes = "posting.sheet.words", .is_whole = true};
    const uint8_t why = sheet_why(post, found);
    const approval_words_will will = will_in_words(post->will);
    const uint8_t is_typed = found->edits_live != 0 && post->next.typed.len > 0 ? 1u : 0u;
    approval_sheet_add(&sum, found->hash, sizeof found->hash);
    approval_sheet_add(&sum, found->around, sizeof found->around);
    approval_sheet_add(&sum, &post->content->has_zone, sizeof post->content->has_zone);
    approval_sheet_add(&sum, &post->content->zone, sizeof post->content->zone);
    approval_sheet_add(&sum, &found->edits_live, sizeof found->edits_live);
    approval_sheet_add(&sum, &why, sizeof why);
    approval_sheet_add(&sum, &is_typed, sizeof is_typed);
    approval_sheet_add(&sum, post->channel_name.ptr, post->channel_name.len);
    approval_sheet_add(&sum, &will, sizeof will);
    sheet_setup(&sum, found);
    sheet_post(&sum, post);
    memcpy(out, sum.bytes, APPROVAL_SHEET_SUM);
    return sum.is_whole;
}

bool approval_words_sheet_hash(const approval_words_post *post, const posting_content_approval *found,
                               uint8_t out[EDITORIAL_HASH_BYTES]) {
    if (found->has_hash == 0) return false;
    memcpy(out + APPROVAL_SHEET_RULES_AT, post->will.rules, sizeof post->will.rules);
    memcpy(out + APPROVAL_SHEET_DAY_AT, &post->will.day, sizeof post->will.day);
    return sheet_words(post, found, out) && approval_sheet_place(post, found, out + APPROVAL_SHEET_PLACE_AT);
}

int32_t approval_words_sheet_day(const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    int32_t day = 0;
    memcpy(&day, asked + APPROVAL_SHEET_DAY_AT, sizeof day);
    return day;
}

static bool same_place(const uint8_t *shown, const uint8_t *asked) {
    return memcmp(shown + APPROVAL_SHEET_PLACE_AT, asked + APPROVAL_SHEET_PLACE_AT, APPROVAL_SHEET_SUM) == 0;
}

static bool same_words(const uint8_t *shown, const uint8_t *asked) {
    return memcmp(shown, asked, APPROVAL_SHEET_PLACE_AT) == 0;
}

static bool other_rules(const uint8_t *shown, const uint8_t *asked) {
    static const uint8_t none[APPROVAL_WORDS_RULES_BYTES] = {0};
    const uint8_t *now = shown + APPROVAL_SHEET_RULES_AT;
    const uint8_t *then = asked + APPROVAL_SHEET_RULES_AT;
    return memcmp(now, none, sizeof none) != 0 && memcmp(then, none, sizeof none) != 0 && memcmp(now, then, sizeof none) != 0;
}

bool approval_words_put_hash(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    uint8_t shown[EDITORIAL_HASH_BYTES];
    if (!approval_words_sheet_hash(post, found, shown)) return false;
    posting_view_buf_hex(buf, shown, sizeof shown);
    return true;
}

uint8_t approval_words_sheet_why(const approval_words_post *post, const posting_content_approval *found,
                                 const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    uint8_t shown[EDITORIAL_HASH_BYTES];
    if (!approval_words_sheet_hash(post, found, shown)) return POSTING_REASON_STALE_HASH;
    if (memcmp(shown, asked, sizeof shown) == 0) return POSTING_REASON_OK;
    if (same_place(shown, asked)) {
        if (same_words(shown, asked)) return POSTING_REASON_DAY_CHANGED;
        return other_rules(shown, asked) ? POSTING_REASON_RULE_CHANGED : POSTING_REASON_STALE_HASH;
    }
    if (same_words(shown, asked)) return POSTING_REASON_PLACE_CHANGED;
    return approval_words_sheet_moved(post, found, asked).shown.kind != 0 ? POSTING_REASON_PLACE_CHANGED : POSTING_REASON_STALE_HASH;
}

__attribute__((noinline)) static bool sheet_was_for(const approval_words_post *post, const sheet_place_then *then, const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    posting_content_approval found = *then->found;
    uint8_t half[APPROVAL_SHEET_SUM];
    found.route.is_test = then->is_test;
    if (!posting_route_place_of(then->ids, then->is_test != 0 ? POSTING_ROUTE_ACCOUNT_TEST : POSTING_ROUTE_ACCOUNT_LIVE, found.route.place)) return false;
    return approval_sheet_place(post, &found, half) && memcmp(half, asked + APPROVAL_SHEET_PLACE_AT, sizeof half) == 0;
}

static uint8_t sheet_kind(const posting_route_ids *now, const posting_route_ids *shown) {
    static const uint8_t order[POSTING_ROUTE_PLACE_KINDS] = {EDITORIAL_ROUTE_ID_CHAT, EDITORIAL_ROUTE_ID_PAGE, EDITORIAL_ROUTE_ID_LOCATION,
                                                             EDITORIAL_ROUTE_ID_CHANNEL, EDITORIAL_ROUTE_ID_USER, EDITORIAL_ROUTE_ID_MEMBER,
                                                             EDITORIAL_ROUTE_ID_ACCOUNT};
    uint8_t first = 0;
    for (uint32_t index = 0; index < POSTING_ROUTE_PLACE_KINDS; index++) {
        const core_str_t number = posting_route_id_of(now, order[index]);
        if (number.len == 0) continue;
        if (shown != NULL && !core_str_eq(number, posting_route_id_of(shown, order[index]))) return order[index];
        if (first == 0) first = order[index];
    }
    return first;
}

posting_lines_moved approval_words_sheet_moved(const approval_words_post *post, const posting_content_approval *found,
                                               const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    const posting_route_ids *now = posting_route_ids_for(&post->content->places, &found->subject);
    const posting_route_ids *const before = posting_route_ids_before(&post->content->places, &found->subject);
    const sheet_place_then thens[] = {{.ids = now, .found = found, .is_test = 0u}, {.ids = now, .found = found, .is_test = 1u},
                                      {.ids = before, .found = found, .is_test = 0u}, {.ids = before, .found = found, .is_test = 1u}};
    const uint8_t bots = posting_content_by_hand(post->content, found->subject.channel) ? 0u : 1u;
    const uint8_t bot_now = found->route.is_test != 0 ? bots : 0u;
    uint8_t shown[EDITORIAL_HASH_BYTES];
    posting_lines_moved moved = {.now = posting_lines_place_of(now, sheet_kind(now, NULL), bot_now)};
    for (uint32_t index = 0; index < sizeof thens / sizeof thens[0]; index++) {
        const sheet_place_then then = thens[index];
        const uint8_t kind = sheet_kind(now, then.ids);
        if (then.ids == NULL || !sheet_was_for(post, &then, asked)) continue;
        moved.now = posting_lines_place_of(now, kind, bot_now);
        moved.shown = posting_lines_place_of(then.ids, kind, then.is_test != 0 ? bots : 0u);
        moved.has_new_words = !approval_words_sheet_hash(post, found, shown) || !same_words(shown, asked);
        break;
    }
    return moved;
}

void approval_words_refuse_day(posting_view_buf *buf, const posting_when_moment *due, const posting_when_moment *then) {
    if (due->utc != 0 && then->is_local != 0) approval_words_other_day(buf, due, then);
    else posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_DAY_CHANGED));
}

void approval_words_refuse_place(posting_view_buf *buf, const posting_lines_moved *moved, core_str_t channel_name) {
    posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_PLACE_CHANGED));
    posting_lines_put_moved(buf, moved, channel_name);
}

uint8_t approval_words_waits_flags(bool disabled, bool stopped, bool switched_off) {
    uint8_t waits = APPROVAL_WORDS_WAITS_NOT;
    if (disabled) waits |= APPROVAL_WORDS_WAITS_CHANNEL;
    if (stopped) waits |= APPROVAL_WORDS_WAITS_STOPPED;
    if (switched_off) waits |= APPROVAL_WORDS_WAITS_SWITCH;
    return waits;
}

approval_words_will approval_words_will_change(bool is_channel_hold, pub_follow_hold hold, uint8_t waits) {
    if (is_channel_hold) hold = PUB_FOLLOW_HOLD_CHANNEL;
    if (hold != PUB_FOLLOW_HOLD_NONE) return (approval_words_will){.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = hold};
    return (approval_words_will){.kind = APPROVAL_WORDS_CHANGES, .waits = waits};
}

approval_words_will approval_words_will_keep(const approval_words_post *post) {
    const bool is_posted = post->next.hold == PUB_FOLLOW_HOLD_POSTED;
    return (approval_words_will){.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = is_posted ? PUB_FOLLOW_HOLD_POSTED : PUB_FOLLOW_HOLD_CHANNEL};
}

bool approval_words_note_pause(approval_words_will *will, uint64_t left_s) {
    if (left_s == 0 || will->kind != APPROVAL_WORDS_CHANGES) return false;
    will->waits |= APPROVAL_WORDS_WAITS_PAUSE;
    return true;
}

approval_words_will approval_words_will_send(const approval_words_send *send) {
    approval_words_will will = {.kind = send->by_itself != 0u ? APPROVAL_WORDS_GOES_OUT : APPROVAL_WORDS_NEEDS_SCHEDULE,
                                .waits = APPROVAL_WORDS_WAITS_PERSON};
    if (send->no_time != 0u) will.time = POSTING_WHEN_NO_TIME_LEFT;
    if (send->no_leaves != 0u) will.time = send->entry_state == EDITORIAL_POST_DRAFT ? send->time_outcome : POSTING_WHEN_NO_CLOCK;
    if (send->is_api != 0u) {
        will.waits = send->waits;
        if (send->no_place != 0u) will.waits |= APPROVAL_WORDS_WAITS_PLACE;
    }
    if (send->older_live == POSTING_CONTENT_LIVE_LEAVING) will.waits |= APPROVAL_WORDS_WAITS_OLD;
    return will;
}

bool approval_words_edit_signs_refused(posting_view_buf *words, core_str_t *text, const text_signs_found *signs,
                                       posting_view_buf *room) {
    if (signs->tabs + signs->breaks + signs->refused == 0u) return false;
    if (text_signs_clean(text, room->data, room->cap) && text->len <= UINT16_MAX) return false;
    text_signs_say_refused(words, *text, signs);
    return true;
}

void approval_words_put_changed_text(posting_view_buf *words, const text_signs_found *signs, core_str_t text) {
    text_signs_say_changed(words, signs);
    text_signs_put_stored(words, text);
}

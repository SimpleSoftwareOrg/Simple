#include <string.h>

#include "systems/posting/editorial/approval_words/src/approval_sheet_sum.h"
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

static bool sheet_was_for(const approval_words_post *post, const sheet_place_then *then, const uint8_t asked[EDITORIAL_HASH_BYTES]) {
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
    const posting_route_ids *const held[2] = {now, posting_route_ids_before(&post->content->places, &found->subject)};
    uint8_t shown[EDITORIAL_HASH_BYTES];
    posting_lines_moved moved = {.now = posting_lines_place_of(now, sheet_kind(now, NULL), found->route.is_test)};
    for (uint32_t index = 0; index < 4u; index++) {
        const sheet_place_then then = {.ids = held[index / 2u], .found = found, .is_test = (index & 1u) != 0 ? 1u : 0u};
        const uint8_t kind = sheet_kind(now, then.ids);
        if (then.ids == NULL || !sheet_was_for(post, &then, asked)) continue;
        moved.now = posting_lines_place_of(now, kind, found->route.is_test);
        moved.shown = posting_lines_place_of(then.ids, kind, then.is_test);
        moved.has_new_words = !approval_words_sheet_hash(post, found, shown) || !same_words(shown, asked);
        break;
    }
    return moved;
}

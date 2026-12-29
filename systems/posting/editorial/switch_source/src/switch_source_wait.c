#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"

typedef struct switch_source_verdict {
    uint8_t is_listed;
    uint8_t waits;
    uint8_t reserved[6];
} switch_source_verdict;

_Static_assert(GOES_OUT_WHYS == 16, "every reason of goes_out has its verdict here");

static const switch_source_verdict switch_source_verdicts[GOES_OUT_WHYS] = {
    [GOES_OUT_BY_ITSELF] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_DISABLED] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_OFF] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_STOPPED] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_NO_PLACE] = {1u, SWITCH_LIST_WAITS_PLACE, {0}},
    [GOES_OUT_OLD_ONLINE] = {0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_QUIET_DAY] = {1u, SWITCH_LIST_WAITS_QUIET_DAY, {0}},
    [GOES_OUT_PAUSED] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_NO_YES] = {0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_TOO_LONG] = {1u, SWITCH_LIST_WAITS_TOO_LONG, {0}},
    [GOES_OUT_NO_KEY] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_BY_HAND] = {0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_AT_THE_DESK] = {0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_LATER] = {1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    [GOES_OUT_NOT_ALLOWED] = {1u, SWITCH_LIST_WAITS_WORD, {0}},
    [GOES_OUT_HANDED_OVER] = {0u, SWITCH_LIST_WAITS_NOTHING, {0}}
};

static bool switch_source_channel_disabled(const switch_source_facts *source) {
    const publications_channel *held = posting_pub_channel_of(source->goes->held.channels, source->channel);
    if (source->goes->content->channels[source->channel - 1u].enabled == 0u) return true;
    return held != NULL && held->enabled == 0u;
}

static uint8_t switch_source_deletion_waits(const switch_source_thing *thing) {
    const posting_content_state *content = thing->source->goes->content;
    uint32_t slot;
    if (thing->pub_id == NULL) return SWITCH_LIST_WAITS_NOTHING;
    slot = posting_book_find_pub(content->pubs, thing->pub_id);
    if (slot >= POSTING_CONTENT_PUBS_CAP) return SWITCH_LIST_WAITS_NOTHING;
    if (posting_book_sent_place(&content->pubs[slot]) == NULL) return SWITCH_LIST_WAITS_NOTHING;
    return posting_content_place_held(content, thing->pub_id) ? SWITCH_LIST_WAITS_NOTHING : SWITCH_LIST_WAITS_PLACE;
}

static bool switch_source_judge(const switch_source_thing *thing, uint8_t *waits) {
    const goes_out_facts *goes = thing->source->goes;
    goes_out_plan plan = {0};
    goes_out_why why;
    size_t index;
    plan.post_id = thing->post_id;
    plan.due_utc = thing->kind == SWITCH_LIST_NEW_POST ? thing->due_utc : 0;
    plan.channel = thing->source->channel;
    plan.is_quiet = switch_source_is_quiet(thing) ? 1u : 0u;
    why = goes_out_when_open(goes, &plan);
    index = (size_t)why;
    if (index >= GOES_OUT_WHYS) {
        *waits = SWITCH_LIST_WAITS_NOTHING;
        return false;
    }
    *waits = switch_source_verdicts[index].waits;
    return switch_source_verdicts[index].is_listed != 0u;
}

static bool switch_source_has_no_time(const switch_source_thing *thing) {
    return thing->kind == SWITCH_LIST_NEW_POST && thing->pub_id == NULL && thing->due_utc == 0;
}

static uint8_t switch_source_last_wait(const switch_source_thing *thing) {
    const switch_source_facts *source = thing->source;
    if (goes_out_key_of(source->goes, source->channel) == GOES_OUT_KEY_MISSING) return SWITCH_LIST_WAITS_KEY;
    return switch_source_has_no_time(thing) ? SWITCH_LIST_WAITS_TIME : SWITCH_LIST_WAITS_NOTHING;
}

static void switch_source_fill_item(const switch_source_thing *thing, uint8_t waits, switch_list_item *item) {
    *item = (switch_list_item){0};
    memcpy(item->post_id, thing->post_id, SWITCH_LIST_ID_BYTES);
    if (thing->pub_id != NULL) memcpy(item->pub_id, thing->pub_id, SWITCH_LIST_ID_BYTES);
    item->due_utc = thing->kind == SWITCH_LIST_NEW_POST ? thing->due_utc : 0;
    item->revision = thing->revision;
    item->kind = thing->kind;
    item->waits = waits;
    item->is_under_way = thing->is_under_way;
    item->has_no_time = switch_source_has_no_time(thing) ? 1u : 0u;
    item->place_sum = switch_source_place_sum(thing);
    if (thing->post != NULL && thing->post->text_bytes <= POSTING_BOOK_TEXT_MAX) {
        item->text.ptr = thing->post->text;
        item->text.len = thing->post->text_bytes;
    }
}

bool switch_source_thing_finish(const switch_source_thing *thing, switch_list_item *out) {
    uint8_t waits = SWITCH_LIST_WAITS_NOTHING;
    bool is_listed = true;
    if (thing->kind != SWITCH_LIST_DELETION) is_listed = switch_source_judge(thing, &waits);
    else waits = switch_source_deletion_waits(thing);
    if (!is_listed && thing->is_under_way == 0u) return false;
    if (!is_listed) waits = SWITCH_LIST_WAITS_NOTHING;
    if (switch_source_channel_disabled(thing->source)) waits = SWITCH_LIST_WAITS_ENABLED;
    else if (waits == SWITCH_LIST_WAITS_NOTHING) waits = switch_source_last_wait(thing);
    switch_source_fill_item(thing, waits, out);
    return true;
}

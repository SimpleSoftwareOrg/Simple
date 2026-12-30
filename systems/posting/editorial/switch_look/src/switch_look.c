#include "systems/posting/editorial/switch_look/switch_look.h"

#include <string.h>

#include "systems/posting/editorial/switch_source/switch_source.h"

static const char switch_look_unreadable[] =
    "Not switched on: what would go out by itself cannot be shown whole, so nobody can agree to it. Nothing was changed.\n";

static const char switch_look_too_many[] =
    "Not switched on: more than 128 things wait for this channel, too many for anybody to read before a yes. Reject the "
    "posts that shall not go out, then switch on again. Nothing was changed.\n";

static void switch_look_say(switch_list_text *text, const char *words) {
    const size_t bytes = strlen(words);
    text->used = 0u;
    if (text->data == NULL || text->cap < bytes) return;
    memcpy(text->data, words, bytes);
    text->used = bytes;
}

static bool switch_look_is_too_long(const switch_list_sum *sum, switch_list_text *text) {
    if (sum->count == UINT32_MAX || sum->count <= SWITCH_LOOK_MOST) return false;
    switch_look_say(text, switch_look_too_many);
    return true;
}

static bool switch_look_fits(const switch_look_ask *ask, const switch_list_sum *sum) {
    return sum->count != UINT32_MAX && ask->has_code != 0u && switch_list_code_fits(sum, ask->code);
}

static void switch_look_show(const switch_look_ask *ask, const switch_list_ask *whole, const switch_list_sum *sum,
                             switch_list_text *text) {
    switch_list_ask list = *whole;
    list.from = ask->from <= sum->count ? ask->from : 1u;
    list.is_code_wrong = ask->has_code != 0u && !switch_look_fits(ask, sum) ? 1u : 0u;
    if (sum->count != UINT32_MAX) switch_list_write(text, &list, sum);
    if (text->is_full || text->used == 0u) switch_look_say(text, switch_look_unreadable);
}

bool switch_look_agrees(const switch_look_ask *ask, switch_list_text *text, switch_list_sum *sum) {
    const switch_source_facts facts = {.goes = ask->goes, .channel = ask->channel};
    const switch_list_ask list = {.facts = &facts, .read = switch_source_read, .zone = ask->zone, .tool = ask->tool,
                                  .now_utc = ask->goes->held.now_utc, .places = SWITCH_SOURCE_PLACES, .channel = ask->channel};
    switch_list_sum_of(&list, sum);
    if (sum->count == 0u) return true;
    if (switch_look_is_too_long(sum, text)) return false;
    if (ask->from <= 1u && switch_look_fits(ask, sum)) return true;
    switch_look_show(ask, &list, sum, text);
    return false;
}

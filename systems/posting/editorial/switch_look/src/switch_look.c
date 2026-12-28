#include "systems/posting/editorial/switch_look/switch_look.h"

#include <string.h>

#include "systems/posting/editorial/switch_source/switch_source.h"

static const char switch_look_unreadable[] =
    "Not switched on: what would go out by itself cannot be shown whole, so nobody can agree to it. Nothing was changed.\n";

static void switch_look_say_unreadable(switch_list_text *text) {
    const size_t bytes = sizeof switch_look_unreadable - 1u;
    text->used = 0u;
    if (text->data == NULL || text->cap < bytes) return;
    memcpy(text->data, switch_look_unreadable, bytes);
    text->used = bytes;
}

static bool switch_look_fits(const switch_look_ask *ask, const switch_list_sum *sum) {
    return sum->count != UINT32_MAX && ask->has_code != 0u && switch_list_code_fits(sum, ask->code);
}

bool switch_look_agrees(const switch_look_ask *ask, switch_list_text *text, switch_list_sum *sum) {
    const switch_source_facts facts = {.goes = ask->goes, .channel = ask->channel};
    switch_list_ask list = {.facts = &facts, .read = switch_source_read, .zone = ask->zone, .tool = ask->tool,
                            .now_utc = ask->goes->held.now_utc, .places = SWITCH_SOURCE_PLACES, .channel = ask->channel};
    bool is_fitting;
    switch_list_sum_of(&list, sum);
    if (sum->count == 0u) return true;
    is_fitting = switch_look_fits(ask, sum);
    if (is_fitting && ask->from <= 1u) return true;
    list.from = ask->from <= sum->count ? ask->from : 1u;
    list.is_code_wrong = !is_fitting && ask->has_code != 0u ? 1u : 0u;
    if (sum->count != UINT32_MAX) switch_list_write(text, &list, sum);
    if (text->is_full || text->used == 0u) switch_look_say_unreadable(text);
    return false;
}

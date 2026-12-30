#include <stddef.h>

#include "apps/club/face/system/src/system_card_internal.h"

const char card_rules[] = "slow turn outside offline growth room failed";
const char card_day_states[] = "whole part unknown";
const char card_things[] = "other posts publications drafts contents events series menu shifts recipes products categories articles feedback people notices "
                           "invoices bank_lines nights screens reservations";

typedef struct thing_row {
    const char *name;
    const char *thing;
} thing_row;

static const thing_row thing_rows[] = {
    {"editorial.posts entries", "posts"},
    {"editorial.publications records", "publications"},
    {"editorial.drafting routes", "drafts"},
    {"venue.calendar_content entries", "contents"},
    {"venue.calendar events", "events"},
    {"venue.calendar series", "series"},
    {"endpoints.table menu.list_bytes", "menu"},
    {"endpoints.table menu.tools", "menu"},
    {"endpoints.table menu.families", "menu"},
    {"endpoints.table menu.actions", "menu"},
    {"staff.roster event", "shifts"},
    {"recipes.book recipes", "recipes"},
    {"pos.menu items", "products"},
    {"pos.menu categories.entries", "categories"},
    {"knowhow.book articles", "articles"},
    {"feedback.book request", "feedback"},
    {"venue.people person", "people"},
    {"notify.list records", "notices"},
    {"money.invoices records", "invoices"},
    {"books.book lines", "bank_lines"},
    {"mix.book nights", "nights"},
    {"screenbook.book versions", "screens"},
    {"reservations.book records", "reservations"},
};

bool system_card_covers(core_str_t subject, core_str_t name) {
    return core_str_eq(subject, name) || (name.len > subject.len && name.ptr[subject.len] == '.' && core_str_starts_with(name, subject));
}

const char *system_card_thing(core_str_t name) {
    for (size_t index = 0; index < sizeof thing_rows / sizeof thing_rows[0]; index++) {
        if (system_card_covers(name, core_str_from_cstr(thing_rows[index].name))) return thing_rows[index].thing;
    }
    return "other";
}

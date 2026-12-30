#include "systems/factory_work/screen/catalog/screen_catalog.h"

#include "lib/mod/ui/catalog/ui_catalog.h"

static const ev_field screen_pressed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(screen_pressed, conn), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(screen_pressed, button), .count = 1,
     .bounded = true, .low = SCREEN_BUTTON_ADD, .high = SCREEN_BUTTON_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(screen_pressed, reserved),
     .count = SCREEN_PRESSED_RESERVED},
};

const ev_entry screen_pressed_entry = {
    .name = "screen.pressed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(screen_pressed),
    .fields = screen_pressed_fields, .field_count = sizeof screen_pressed_fields / sizeof screen_pressed_fields[0]};

static const ev_entry *const screen_entries[] = {
    &ui_opened_entry,
    &ui_action_entry,
    &ui_closed_entry,
    &screen_pressed_entry,
    &ui_viewer_entry,
};

static const ev_catalog *const screen_libraries[] = {
    &ui_library,
};

const ev_catalog factory_screen_catalog = {
    .name = "factory.screen",
    .scope = SCREEN_SCOPE,
    .entries = screen_entries,
    .entry_count = sizeof screen_entries / sizeof screen_entries[0],
    .libraries = screen_libraries,
    .library_count = sizeof screen_libraries / sizeof screen_libraries[0],
};

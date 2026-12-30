#include <stddef.h>
#include <string.h>

#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

static bool list_seen_sound(const unsigned char *bytes) {
    resilience_list_seen one;
    memcpy(&one, bytes, sizeof one);
    return resilience_list_seen_sound(&one);
}

static bool copy_seen_sound(const unsigned char *bytes) {
    resilience_copy_seen one;
    memcpy(&one, bytes, sizeof one);
    return resilience_copy_seen_sound(&one);
}

static bool event_aside_sound(const unsigned char *bytes) {
    resilience_event_aside one;
    memcpy(&one, bytes, sizeof one);
    return resilience_event_aside_sound(&one);
}

static bool file_missing_sound(const unsigned char *bytes) {
    resilience_file_missing one;
    memcpy(&one, bytes, sizeof one);
    return resilience_file_missing_sound(&one);
}

static bool files_seen_sound(const unsigned char *bytes) {
    resilience_files_seen one;
    memcpy(&one, bytes, sizeof one);
    return resilience_files_seen_sound(&one);
}

static bool outside_seen_sound(const unsigned char *bytes) {
    resilience_outside_seen one;
    memcpy(&one, bytes, sizeof one);
    return resilience_outside_seen_sound(&one);
}

static bool restart_asked_sound(const unsigned char *bytes) {
    resilience_restart_asked one;
    memcpy(&one, bytes, sizeof one);
    return resilience_restart_asked_sound(&one);
}

static bool machine_busy_sound(const unsigned char *bytes) {
    resilience_machine_busy one;
    memcpy(&one, bytes, sizeof one);
    return resilience_machine_busy_sound(&one);
}

static bool hold_restart_sound(const unsigned char *bytes) {
    resilience_hold_restart one;
    memcpy(&one, bytes, sizeof one);
    return resilience_hold_restart_sound(&one);
}

static bool empty_machine_sound(const unsigned char *bytes) {
    resilience_empty_machine one;
    memcpy(&one, bytes, sizeof one);
    return resilience_empty_machine_sound(&one);
}

static bool restart_now_sound(const unsigned char *bytes) {
    resilience_restart_now one;
    memcpy(&one, bytes, sizeof one);
    return resilience_restart_now_sound(&one);
}

static bool restart_done_sound(const unsigned char *bytes) {
    resilience_restart_done one;
    memcpy(&one, bytes, sizeof one);
    return resilience_restart_done_sound(&one);
}

static bool hand_over_sound(const unsigned char *bytes) {
    resilience_hand_over one;
    memcpy(&one, bytes, sizeof one);
    return resilience_hand_over_sound(&one);
}

static bool warned_sound(const unsigned char *bytes) {
    resilience_warned one;
    memcpy(&one, bytes, sizeof one);
    return resilience_warned_sound(&one);
}

static bool over_sound(const unsigned char *bytes) {
    resilience_over one;
    memcpy(&one, bytes, sizeof one);
    return resilience_over_sound(&one);
}

static const struct {
    const ev_entry *entry;
    bool (*sound)(const unsigned char *bytes);
} checked[] = {
    {&resilience_list_seen_entry, list_seen_sound},
    {&resilience_copy_seen_entry, copy_seen_sound},
    {&resilience_event_aside_entry, event_aside_sound},
    {&resilience_file_missing_entry, file_missing_sound},
    {&resilience_files_seen_entry, files_seen_sound},
    {&resilience_outside_seen_entry, outside_seen_sound},
    {&resilience_restart_asked_entry, restart_asked_sound},
    {&resilience_machine_busy_entry, machine_busy_sound},
    {&resilience_hold_restart_entry, hold_restart_sound},
    {&resilience_empty_machine_entry, empty_machine_sound},
    {&resilience_restart_now_entry, restart_now_sound},
    {&resilience_restart_done_entry, restart_done_sound},
    {&resilience_hand_over_entry, hand_over_sound},
    {&resilience_warned_entry, warned_sound},
    {&resilience_over_entry, over_sound},
};

bool resilience_kit_sound(const resilience_kit_record *record) {
    for (size_t index = 0; index < sizeof checked / sizeof checked[0]; index++) {
        if (checked[index].entry == resilience_library.entries[record->entry]) return checked[index].sound(record->bytes);
    }
    return true;
}

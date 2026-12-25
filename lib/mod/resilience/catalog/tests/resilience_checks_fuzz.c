#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

enum { MOST = 255 };

typedef enum { IS_ZERO, IS_SET, IS_NONE_OF } demand;

typedef struct rule {
    const ev_entry *entry;
    const char *when;
    uint8_t low;
    uint8_t high;
    const char *then;
    demand demand;
    uint32_t codes;
} rule;

typedef struct bit_rule {
    const ev_entry *entry;
    uint8_t bit;
    const char *then;
} bit_rule;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static resilience_kit_record record;

static const rule rules[] = {
    {&resilience_list_seen_entry, "writer", 1, MOST, "number", IS_SET, 0},
    {&resilience_list_seen_entry, "writer", 1, MOST, "reason", IS_NONE_OF, 0x2BC},
    {&resilience_list_seen_entry, "writer", 0, 0, "reason", IS_NONE_OF, 0x146},
    {&resilience_copy_seen_entry, "state", 1, 2, "differs_system", IS_ZERO, 0},
    {&resilience_copy_seen_entry, "state", 1, 2, "differs_at", IS_ZERO, 0},
    {&resilience_copy_seen_entry, "state", 3, 3, "differs_system", IS_SET, 0},
    {&resilience_copy_seen_entry, "state", 4, 6, "differs_system", IS_ZERO, 0},
    {&resilience_copy_seen_entry, "state", 4, 6, "differs_at", IS_ZERO, 0},
    {&resilience_event_aside_entry, "state", 1, 1, "deaths", IS_NONE_OF, 0x2},
    {&resilience_files_seen_entry, "into", 0, 0, "place", IS_NONE_OF, 0x1E},
    {&resilience_files_seen_entry, "place", 0, 0, "drops", IS_ZERO, 0},
    {&resilience_files_seen_entry, "state", 3, 3, "drops", IS_ZERO, 0},
    {&resilience_files_seen_entry, "place", 0, 0, "state", IS_NONE_OF, 0x6},
    {&resilience_files_seen_entry, "into", 1, MOST, "place", IS_SET, 0},
    {&resilience_files_seen_entry, "into", 1, MOST, "state", IS_NONE_OF, 0x8},
    {&resilience_files_seen_entry, "state", 3, 4, "behind_bytes", IS_ZERO, 0},
    {&resilience_files_seen_entry, "state", 4, 4, "left_out", IS_ZERO, 0},
    {&resilience_files_seen_entry, "place", 4, 4, "state", IS_NONE_OF, 0xE},
    {&resilience_outside_seen_entry, "outcome", 1, 1, "taken_us", IS_SET, 0},
    {&resilience_outside_seen_entry, "outcome", 3, 3, "taken_us", IS_ZERO, 0},
    {&resilience_outside_seen_entry, "outcome", 3, 3, "restored_us", IS_ZERO, 0},
    {&resilience_outside_seen_entry, "equal", 0, 0, "restored_us", IS_ZERO, 0},
    {&resilience_outside_seen_entry, "equal", 1, 2, "restored_us", IS_SET, 0},
    {&resilience_restart_asked_entry, "wish", 0, MOST, "boot", IS_SET, 0},
    {&resilience_machine_busy_entry, "machine", 0, MOST, "boot", IS_SET, 0},
    {&resilience_hold_restart_entry, "sign", 0, MOST, "boot", IS_SET, 0},
    {&resilience_empty_machine_entry, "sign", 0, MOST, "boot", IS_SET, 0},
    {&resilience_empty_machine_entry, "sign", 1, 1, "why", IS_NONE_OF, 0xE},
    {&resilience_empty_machine_entry, "sign", 2, 2, "why", IS_SET, 0},
    {&resilience_restart_now_entry, "why", 0, MOST, "boot", IS_SET, 0},
    {&resilience_restart_done_entry, "how", 0, MOST, "boot_before", IS_SET, 0},
    {&resilience_restart_done_entry, "how", 0, MOST, "boot_after", IS_SET, 0},
    {&resilience_hand_over_entry, "why", 2, 2, "asked", IS_SET, 0},
    {&resilience_hand_over_entry, "why", 1, 1, "asked", IS_ZERO, 0},
    {&resilience_hand_over_entry, "why", 3, 3, "asked", IS_ZERO, 0},
    {&resilience_over_entry, "how", 1, 2, "until_us", IS_ZERO, 0},
    {&resilience_over_entry, "how", 3, 3, "until_us", IS_SET, 0},
    {&resilience_over_entry, "how", 4, 4, "until_us", IS_ZERO, 0},
};

static const bit_rule bit_rules[] = {
    {&resilience_list_seen_entry, 1, "voters"},      {&resilience_list_seen_entry, 1, "votes"},
    {&resilience_list_seen_entry, 1, "forgot"},      {&resilience_list_seen_entry, 2, "whole"},
    {&resilience_list_seen_entry, 4, "gap_from_us"}, {&resilience_list_seen_entry, 4, "gap_because"},
    {&resilience_list_seen_entry, 8, "place"},       {&resilience_list_seen_entry, 16, "asides"},
    {&resilience_copy_seen_entry, 1, "place"},       {&resilience_copy_seen_entry, 2, "behind_ms"},
};

static const char *const keys[] = {
    "m", "m", "m", "l", "l", "lm", "lm", "ma", "ma", "s", "s", "s", "s", "s", "ms", "msa", "msa", "ms", "la", "la", "-", "s",
};

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t width_of(const ev_field *field) {
    static const uint8_t widths[] = {[EV_U8] = 1, [EV_U16] = 2, [EV_U32] = 4, [EV_U64] = 8, [EV_I64] = 8, [EV_CHAR] = 1};
    return widths[field->scalar];
}

static uint64_t value_at(const ev_field *field, uint32_t part) {
    uint64_t value = 0;
    uint32_t width = width_of(field);
    memcpy(&value, record.bytes + field->offset + (size_t)part * width, width);
    return value;
}

static uint64_t value_of(const ev_entry *entry, const char *name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return value_at(&entry->fields[index], 0);
    }
    abort();
}

static void fit_field(const ev_field *field) {
    if (!field->bounded) return;
    for (uint32_t part = 0; part < field->count; part++) {
        uint64_t low = (uint64_t)field->low;
        uint64_t span = (uint64_t)field->high - low + 1;
        uint64_t value = low + value_at(field, part) % span;
        memcpy(record.bytes + field->offset + (size_t)part * width_of(field), &value, width_of(field));
    }
}

static bool demand_holds(const rule *one) {
    uint64_t value = value_of(one->entry, one->then);
    if (one->demand == IS_ZERO) return value == 0;
    if (one->demand == IS_SET) return value != 0;
    return value > 31 || (one->codes >> value & 1u) == 0;
}

static bool rules_hold(const ev_entry *entry) {
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        const rule *one = &rules[index];
        if (one->entry != entry) continue;
        uint64_t given = value_of(entry, one->when);
        if (given >= one->low && given <= one->high && !demand_holds(one)) return false;
    }
    for (size_t index = 0; index < sizeof bit_rules / sizeof bit_rules[0]; index++) {
        const bit_rule *one = &bit_rules[index];
        if (one->entry == entry && (value_of(entry, "known") & one->bit) == 0 && value_of(entry, one->then) != 0) return false;
    }
    return true;
}

static bool set_is_word(const char *set) {
    size_t length = 0;
    while (length < RESILIENCE_SET_BYTES && set[length] != 0) length++;
    if (length == 0 || strchr("abcdefghijklmnopqrstuvwxyz", set[0]) == NULL) return false;
    for (size_t index = 0; index < length; index++) {
        if (strchr("abcdefghijklmnopqrstuvwxyz0123456789-", set[index]) == NULL) return false;
    }
    for (size_t index = length; index < RESILIENCE_SET_BYTES; index++) {
        if (set[index] != 0) return false;
    }
    return true;
}

static bool set_is_empty(const char *set) {
    static const char nothing[RESILIENCE_SET_BYTES];
    return memcmp(set, nothing, sizeof nothing) == 0;
}

static bool key_holds(const ev_entry *entry, const char *set) {
    char given[5] = {0};
    size_t length = 0;
    uint64_t what = value_of(entry, "what");
    if (value_of(entry, "list") != 0) given[length++] = 'l';
    if (value_of(entry, "machine") != 0) given[length++] = 'm';
    if (!set_is_empty(set)) given[length++] = 's';
    if (value_of(entry, "about") != 0) given[length++] = 'a';
    if (what > sizeof keys / sizeof keys[0]) return true;
    if (what != RESILIENCE_WARNS_NO_ROOM) return strcmp(given, keys[what - 1]) == 0;
    return strcmp(given, "lm") == 0 || (length == 1 && given[0] != 'a');
}

static bool list_holds(void) {
    resilience_list_seen seen;
    memcpy(&seen, record.bytes, sizeof seen);
    for (uint32_t machine = 0; machine <= RESILIENCE_MACHINE_MOST; machine++) {
        bool voter = (seen.voters >> machine & 1u) != 0;
        bool votes = (seen.votes >> machine & 1u) != 0;
        bool forgot = (seen.forgot >> machine & 1u) != 0;
        bool whole = (seen.whole >> machine & 1u) != 0;
        if ((votes || forgot) && !voter) return false;
        if (votes && forgot) return false;
        if (machine == 0 && (voter || whole)) return false;
    }
    return true;
}

static bool event_holds(void) {
    return value_of(&resilience_event_aside_entry, "machines") % 2 == 0;
}

static bool file_holds(void) {
    static const uint8_t nothing[RESILIENCE_DIGEST_BYTES];
    return memcmp(record.bytes, nothing, sizeof nothing) != 0;
}

static bool files_hold(void) {
    resilience_files_seen seen;
    memcpy(&seen, record.bytes, sizeof seen);
    bool same = seen.into == seen.from;
    if (!set_is_word(seen.set)) return false;
    if (seen.into == 0 || seen.place > 4) return true;
    if (seen.place == 1) return !same;
    return same && (seen.place == 4 || seen.state != 4);
}

static bool outside_holds(void) {
    resilience_outside_seen seen;
    memcpy(&seen, record.bytes, sizeof seen);
    return set_is_word(seen.set);
}

static bool restart_holds(void) {
    return value_of(&resilience_restart_done_entry, "boot_before") != value_of(&resilience_restart_done_entry, "boot_after");
}

static bool hand_holds(void) {
    return value_of(&resilience_hand_over_entry, "from") != value_of(&resilience_hand_over_entry, "into");
}

static bool warned_holds(void) {
    resilience_warned warned;
    memcpy(&warned, record.bytes, sizeof warned);
    return key_holds(&resilience_warned_entry, warned.set) && (set_is_empty(warned.set) || set_is_word(warned.set));
}

static bool over_holds(void) {
    resilience_over over;
    memcpy(&over, record.bytes, sizeof over);
    return key_holds(&resilience_over_entry, over.set) && (set_is_empty(over.set) || set_is_word(over.set));
}

static const struct {
    const ev_entry *entry;
    bool (*holds)(void);
} others[] = {
    {&resilience_list_seen_entry, list_holds},
    {&resilience_event_aside_entry, event_holds},
    {&resilience_file_missing_entry, file_holds},
    {&resilience_files_seen_entry, files_hold},
    {&resilience_outside_seen_entry, outside_holds},
    {&resilience_restart_done_entry, restart_holds},
    {&resilience_hand_over_entry, hand_holds},
    {&resilience_warned_entry, warned_holds},
    {&resilience_over_entry, over_holds},
};

static bool others_hold(const ev_entry *entry) {
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        if (others[index].entry == entry) return others[index].holds();
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    memset(&record, 0, sizeof record);
    record.entry = data[0] % RESILIENCE_KIT_ENTRIES;
    const ev_entry *entry = resilience_library.entries[record.entry];
    size_t given = size - 1 < entry->fixed_bytes ? size - 1 : entry->fixed_bytes;
    if (given > 0) memcpy(record.bytes, data + 1, given);
    for (uint16_t index = 0; index < entry->field_count; index++) fit_field(&entry->fields[index]);
    require(resilience_kit_valid(&record));
    require(resilience_kit_sound(&record) == (rules_hold(entry) && others_hold(entry)));
    return 0;
}

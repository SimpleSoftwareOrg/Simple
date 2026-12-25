#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = EXPLORE_KIT_BYTES, CHANGE_BYTES = 3, PLACES = 256, CODES = 24, SMALL = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char room[ROOM];
static explore_kit_record record;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t value_of(const char *name) {
    const explore_kit_field *field = explore_kit_find(record.entry, core_str_from_cstr(name));
    require(field != NULL);
    uint32_t width = explore_kit_width(field->scalar);
    uint64_t together = 0;
    for (uint32_t element = 0; element < field->count; element++) {
        together |= explore_kit_number(record.bytes + field->offset + element * width, width);
    }
    return together;
}

static bool both(const char *one, const char *other) {
    return (value_of(one) != 0) == (value_of(other) != 0);
}

static void check_judged(bool sound) {
    explore_judged judged;
    uint32_t length = record.length - EXPLORE_JUDGED_BYTES;
    unsigned char *start = room + ROOM - length;
    memcpy(&judged, record.bytes, sizeof judged);
    if (length != 0) memcpy(start, record.bytes + sizeof judged, length);
    require(explore_judged_sound(&judged, (ev_bytes){.bytes = start, .len = length}) == sound);
    if (length < EXPLORE_JUDGED_ROW_BYTES) return;
    require(!explore_judged_sound(&judged, (ev_bytes){.bytes = start, .len = length - EXPLORE_JUDGED_ROW_BYTES}));
}

static void check_found(void) {
    require(value_of("cause") != 0 && value_of("rule_part") != 0 && value_of("app_digest") != 0 && value_of("list_digest") != 0);
    require(value_of("way") != EXPLORE_WAY_OLD_AND_NEW || value_of("old_digest") != 0);
    require(value_of("way") >= EXPLORE_WAY_RANDOM_INPUT || (value_of("generator") != 0 && value_of("screens_digest") != 0));
}

static void check_opened(void) {
    require(value_of("cause") != 0 && value_of("rule_part") != 0 && value_of("list_digest") != 0);
    require(value_of("came_back") <= value_of("runs"));
    require((value_of("came_back") == value_of("runs")) == (value_of("about") == EXPLORE_ABOUT_PRODUCT));
}

static void check_closed(void) {
    require(value_of("cause") != 0 && value_of("app_first") <= value_of("version") && value_of("screens_first") <= value_of("version"));
    require(!both("item.seq", "said") && both("item.seq", "item.cluster") && both("item.seq", "item.epoch"));
    if (value_of("said") == 0 || value_of("how") < EXPLORE_HOW_NO_FAULT || value_of("how") > EXPLORE_HOW_RIGHT) return;
    require(value_of("person") != 0 && value_of("quiet") != 0 && value_of("good_version") == 0);
}

static void check_told(void) {
    bool of_program = value_of("what") != EXPLORE_TOLD_SCREENS;
    require((value_of("app_digest") != 0) == of_program && (value_of("screens_digest") == 0) == of_program);
    require(both("app_digest", "project") && both("app_digest", "kind") && both("app_digest", "name_bytes"));
    require(both("source", "source_system"));
}

static void check_sound(void) {
    if (record.entry == EXPLORE_KIT_FOUND) check_found();
    if (record.entry == EXPLORE_KIT_CASE_OPENED) check_opened();
    if (record.entry == EXPLORE_KIT_CASE_CLOSED) check_closed();
    if (record.entry == EXPLORE_KIT_VERSION_TOLD) check_told();
    if (record.entry == EXPLORE_KIT_TARGET) require(value_of("app_digest") != 0 && both("screens_first", "screens_digest"));
    if (record.entry == EXPLORE_KIT_RULE_NAMED) require((value_of("target") != 0) == (value_of("rule_family") == EXPLORE_FAMILY_APP));
}

static void change(const uint8_t *data, size_t size) {
    for (size_t start = 0; start + CHANGE_BYTES <= size; start += CHANGE_BYTES) {
        size_t place = (data[start] + (size_t)PLACES * data[start + 1]) % record.length;
        record.bytes[place] = data[start + 2];
    }
}

static void change_codes(const uint8_t *data, size_t size) {
    uint32_t end = explore_library.entries[record.entry]->fixed_bytes;
    for (size_t start = 0; start + 2 <= size; start += 2) record.bytes[end - 1 - data[start] % CODES] = data[start + 1] % SMALL;
}

static void take_any(const uint8_t *data, size_t size, uint32_t entry) {
    size_t given = size < EXPLORE_KIT_BYTES ? size : EXPLORE_KIT_BYTES;
    memset(&record, 0, sizeof record);
    record.entry = entry;
    if (given != 0) memcpy(record.bytes, data, given);
    while (record.length < given) record.length++;
}

static void take_good(const uint8_t *data, size_t size) {
    require(explore_kit_read(core_str_from_cstr(explore_kit_good[data[1] % EXPLORE_KIT_GOOD]), &record));
    require(explore_kit_is_valid(&record) && explore_kit_is_sound(&record));
    if (data[0] % 2 == 0) change(data + 2, size - 2);
    if (data[0] % 2 != 0) change_codes(data + 2, size - 2);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if (data[0] % 4 != 0) take_good(data, size);
    if (data[0] % 4 == 0) take_any(data + 2, size - 2, data[1] % EXPLORE_KIT_ENTRIES);
    if (evcat_layout(explore_library.entries[record.entry], record.bytes, record.length) != EVCAT_VALID) return 0;
    bool sound = explore_kit_is_sound(&record);
    if (record.entry == EXPLORE_KIT_JUDGED) check_judged(sound);
    if (sound) check_sound();
    return 0;
}

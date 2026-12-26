#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/nameno/nameno.h"
#include "systems/factory_faults/fault/catalog/fault_sound.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { CHANGE_BYTES = 3, PLACES = 256, SMALL = 16, FORMS = 6 };

enum { SEQ_BYTES = 8, KEY_BYTES = 16, DIGEST = 32 };

enum { KINDED_WRITER = 16, KINDED_TREE = 32, KINDED_FORM = 70, KINDED_WRITTEN_BY = 71, KINDED_BY = 72, KINDED_RUN = 24, KINDED_PERSON = 64 };

enum { ANSWERED_CHECK = 24, ANSWERED_NAME = 44, ANSWERED_ANSWER = 46, ANSWERED_SEES = 47 };

enum { PROVEN_CHECK = 16, PROVEN_VERSION = 24, PROVEN_HASH = 40, PROVEN_GOOD = 72, PROVEN_WANTED = 76, PROVEN_REPEATS = 84, PROVEN_PARTS = 88, PROVEN_BY = 92 };

enum { EXCUSE_UNTIL = 32, EXCUSE_PERSON = 40, EXCUSE_SEAL = 56, EXCUSE_ASKS = 60, EXCUSED_UNTIL = 24, EXCUSED_ASKS = 36 };

enum { CONTROL_KIND = 24, CONTROL_HASH = 48, CONTROL_NAME = 90, CONTROL_WHAT = 92, SWEEP_HASH = 64 };

enum { CLOSED_CHECK = 32, CLOSED_OTHER = 40, CLOSED_UNTIL = 48, CLOSED_HOW = 68, CLOSED_ANSWER = 71, CLOSED_SEES = 72 };

enum { LOST_UNTIL = 8, LOST_OWN = 16, LOST_ASKS = 24, LOST_WORD = 25, LOST_CODE = 26, WISH_KIND = 12, WISH_BY = 13, WISH_CODE = 14 };

enum { WORK_CAUSE = 32, WORK_CAUSE_KIND = 44, WORK_HOW = 45, WORK_OTHER = 16, FAILED_CHECK = 16, FAILED_VERSION = 24, FAILED_ANSWER = 36, FAILED_SEES = 37 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static fault_kit_record record;
static unsigned char tight[FAULT_KIT_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t number_at(size_t place, size_t width) {
    uint64_t number = 0;
    for (size_t index = width; index > 0; index--) number = number << 8 | record.bytes[place + index - 1];
    return number;
}

static bool any_at(size_t place, size_t width) {
    for (size_t index = 0; index < width; index++) {
        if (record.bytes[place + index] != 0) return true;
    }
    return false;
}

static bool is_test(uint8_t answer) {
    return answer >= 2 && answer <= 4;
}

static void check_opened(void) {
    require(record.bytes[40] >= 1 && record.bytes[40] <= 3);
    require(any_at(KEY_BYTES, SEQ_BYTES) == any_at(KEY_BYTES + SEQ_BYTES, 4) && any_at(KEY_BYTES, SEQ_BYTES) == any_at(KEY_BYTES + SEQ_BYTES + 4, 4));
}

static void check_refused(void) {
    require(record.bytes[29] >= 1 && record.bytes[29] <= 3);
}

static void check_name(size_t fixed) {
    require(record.length > fixed && record.bytes[fixed] != ' ' && record.bytes[record.length - 1] != ' ');
    for (size_t place = fixed; place < record.length; place++) {
        uint8_t byte = record.bytes[place];
        require((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == ' ' || byte == '-');
        require(byte != ' ' || record.bytes[place - 1] != ' ');
    }
}

static void check_kinded(void) {
    check_name(80);
    require(any_at(8, SEQ_BYTES));
    require(any_at(KINDED_WRITER, SEQ_BYTES) == (record.bytes[KINDED_WRITTEN_BY] == 2));
    require(any_at(KINDED_TREE, DIGEST) == (record.bytes[KINDED_FORM] != 0));
    require(record.bytes[KINDED_FORM] != 1 || !any_at(KINDED_TREE + 20, 12));
    require(record.bytes[KINDED_BY] != 1 || any_at(KINDED_PERSON, 4));
    require(record.bytes[KINDED_BY] != 2 || any_at(KINDED_RUN, SEQ_BYTES));
}

static void check_answered(void) {
    uint8_t answer = record.bytes[ANSWERED_ANSWER];
    require(answer >= 1 && answer <= 7);
    require(any_at(ANSWERED_CHECK, SEQ_BYTES) == any_at(ANSWERED_NAME, 2));
    require(any_at(ANSWERED_CHECK, SEQ_BYTES) || answer == 1);
    require((record.bytes[ANSWERED_SEES] != 0) == is_test(answer));
    for (size_t place = 56; place < record.length; place++) {
        require(record.bytes[place] >= ' ' && record.bytes[place] != 0x7F);
        require(place == 56 || record.bytes[place] != '/' || record.bytes[place - 1] != '/');
    }
}

static void check_proven(void) {
    uint64_t wanted = number_at(PROVEN_PARTS, 2);
    uint64_t held = number_at(PROVEN_PARTS + 2, 2);
    require(record.bytes[PROVEN_BY] == 3 || (record.bytes[PROVEN_BY] == 1 && any_at(80, 4)));
    require(any_at(PROVEN_HASH, DIGEST) && wanted != 0 && wanted < 128 && (wanted & held) == wanted);
    require((held & 8) == 0 || number_at(PROVEN_REPEATS, 2) >= 20);
    require((held & 16) == 0 || (number_at(PROVEN_WANTED, 4) >= 30 && number_at(PROVEN_GOOD, 4) >= number_at(PROVEN_WANTED, 4)));
    require(any_at(PROVEN_CHECK, SEQ_BYTES) || !any_at(PROVEN_VERSION, SEQ_BYTES));
}

static void check_excuse_wanted(void) {
    require(record.bytes[EXCUSE_ASKS] == (any_at(EXCUSE_UNTIL, SEQ_BYTES) ? 1 : 2));
    require(record.bytes[EXCUSE_SEAL] == 0 || any_at(EXCUSE_PERSON, 4));
    require(record.bytes[EXCUSE_SEAL] != 0 || number_at(54, 2) <= 2048);
}

static void check_excused(void) {
    require(record.bytes[EXCUSED_ASKS] == (any_at(EXCUSED_UNTIL, SEQ_BYTES) ? 1 : 2));
}

static void check_control_wanted(void) {
    require(any_at(CONTROL_KIND, SEQ_BYTES) == any_at(CONTROL_NAME, 2) && any_at(CONTROL_HASH, DIGEST));
    require(record.bytes[CONTROL_WHAT] == 1 || (record.bytes[CONTROL_WHAT] == 2 && any_at(CONTROL_KIND, SEQ_BYTES)));
    if (any_at(CONTROL_NAME, 2)) check_name(104);
}

static void check_sweep_wanted(void) {
    check_name(112);
    require(any_at(0, SEQ_BYTES) && any_at(SWEEP_HASH, DIGEST));
}

static void check_work_closed(void) {
    require(any_at(WORK_CAUSE, SEQ_BYTES) == (record.bytes[WORK_CAUSE_KIND] != 0));
    require(record.bytes[WORK_HOW] >= 1 && record.bytes[WORK_HOW] <= 6);
    require(record.bytes[WORK_HOW] != 4 || any_at(WORK_OTHER, SEQ_BYTES));
}

static void check_wish_lost(void) {
    uint8_t kind = record.bytes[WISH_KIND];
    uint8_t code = record.bytes[WISH_CODE];
    require(any_at(0, SEQ_BYTES) && (kind == 3 || kind == 4 || kind == 14));
    require((record.bytes[WISH_BY] == 1 && code != 1 && code != 2 && code != 5) || (record.bytes[WISH_BY] == 2 && code != 7));
}

static void check_excuse_lost(void) {
    uint8_t word = record.bytes[LOST_WORD];
    bool until = any_at(LOST_UNTIL, SEQ_BYTES);
    require(word >= 3 && word <= 5 && any_at(LOST_OWN, 4) == (word == 3));
    require(record.bytes[LOST_ASKS] == 1 || record.bytes[LOST_ASKS] == 2);
    require(word != 3 || (!until && record.bytes[LOST_CODE] != 5));
    require(word == 3 || until == (record.bytes[LOST_ASKS] == 1));
}

static void check_closed(void) {
    uint8_t how = record.bytes[CLOSED_HOW];
    uint8_t answer = record.bytes[CLOSED_ANSWER];
    require(how >= 1 && how <= 4 && any_at(CLOSED_UNTIL, SEQ_BYTES) == (how == 2) && any_at(CLOSED_OTHER, SEQ_BYTES) == (how == 3));
    require(answer <= 7 && (record.bytes[CLOSED_SEES] != 0) == is_test(answer));
    require(how == 1 ? answer != 0 && (answer == 1 || any_at(CLOSED_CHECK, SEQ_BYTES)) : !any_at(CLOSED_CHECK, SEQ_BYTES));
}

static void check_opened_again(void) {
    require(any_at(32, SEQ_BYTES) == (record.bytes[44] == 1));
}

static void check_guard_failed(void) {
    uint8_t answer = record.bytes[FAILED_ANSWER];
    require(answer >= 1 && answer <= 7 && (answer == 1 || any_at(FAILED_CHECK, SEQ_BYTES)));
    require(any_at(FAILED_VERSION, SEQ_BYTES) == is_test(answer) && (record.bytes[FAILED_SEES] != 0) == is_test(answer));
}

static void check_nothing(void) {}

static void (*const checks[FAULT_KIT_ENTRIES])(void) = {
    check_opened,      check_refused,     check_kinded,        check_answered,     check_proven,       check_excuse_wanted,
    check_excused,     check_control_wanted, check_sweep_wanted, check_work_closed, check_wish_lost, check_excuse_lost,
    check_nothing,     check_closed,      check_opened_again,  check_guard_failed,
};

static void change(const uint8_t *data, size_t size) {
    for (size_t start = 0; start + CHANGE_BYTES <= size; start += CHANGE_BYTES) {
        size_t place = (data[start] + (size_t)PLACES * data[start + 1]) % record.length;
        record.bytes[place] = data[start + 2];
    }
}

static void change_fields(const uint8_t *data, size_t size) {
    const fault_kit_layout *layout = &fault_kit_layouts[record.entry];
    for (size_t start = 0; start + 2 <= size; start += 2) {
        const fault_kit_field *field = &layout->fields[data[start] % layout->field_count];
        memset(record.bytes + field->offset, 0, (size_t)field->count * fault_kit_width(field->scalar));
        record.bytes[field->offset] = data[start + 1] % SMALL;
    }
}

static void take_any(const uint8_t *data, size_t size, uint32_t entry) {
    size_t given = size < sizeof record.bytes ? size : sizeof record.bytes;
    memset(&record, 0, sizeof record);
    record.entry = entry;
    memcpy(record.bytes, data, given);
    while (record.length < given) record.length++;
}

static void name_again(const uint8_t *data, size_t size) {
    static const char letters[] = "a/ -Z\n0:";
    static const size_t numbers[FAULT_KIT_ENTRIES] = {[FAULT_KIT_KINDED] = 8, [FAULT_KIT_ANSWERED] = 24, [FAULT_KIT_CONTROL_WANTED] = 24};
    uint32_t fixed = fault_kit_layouts[record.entry].fixed_bytes;
    uint64_t number = 0;
    if (record.length == fixed) return;
    for (size_t start = 0; start + 2 <= size; start += 2) {
        record.bytes[fixed + data[start] % (record.length - fixed)] = (unsigned char)letters[data[start + 1] % (sizeof letters - 1)];
    }
    if (record.entry == FAULT_KIT_EXCUSE_WANTED) return;
    require(nameno_of((core_str_t){(const char *)record.bytes + fixed, record.length - fixed}, &number));
    memcpy(record.bytes + numbers[record.entry], &number, sizeof number);
}

static void take_name_away(void) {
    if (record.entry != FAULT_KIT_ANSWERED && record.entry != FAULT_KIT_CONTROL_WANTED) return;
    record.length = fault_kit_layouts[record.entry].fixed_bytes;
    memset(record.bytes + 24, 0, SEQ_BYTES);
    memset(record.bytes + (record.entry == FAULT_KIT_ANSWERED ? ANSWERED_NAME : CONTROL_NAME), 0, 2);
}

static void make_record(const uint8_t *data, size_t size) {
    if (data[0] % FORMS == 0) {
        take_any(data + 2, size - 2, data[1] % FAULT_KIT_ENTRIES);
        return;
    }
    require(fault_kit_read(core_str_from_cstr(fault_kit_good[data[1] % FAULT_KIT_ENTRIES]), &record));
    require(fault_kit_is_valid(&record) && fault_kit_is_sound(&record));
    if (data[0] % FORMS == 1) change(data + 2, size - 2);
    if (data[0] % FORMS == 2) name_again(data + 2, size - 2);
    if (data[0] % FORMS == 3) take_name_away();
    if (data[0] % FORMS > 2) change_fields(data + 2, size - 2);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    make_record(data, size);
    unsigned char *start = tight + sizeof tight - record.length;
    if (record.length != 0) memcpy(start, record.bytes, record.length);
    bool sound = fault_sound(fault_catalog.entries[record.entry], start, record.length);
    require(sound == fault_kit_is_sound(&record));
    if (sound && fault_kit_is_valid(&record)) checks[record.entry]();
    return 0;
}

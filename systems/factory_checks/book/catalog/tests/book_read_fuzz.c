#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

enum { CHANGE_BYTES = 3, PLACES = 256, CODES = 24, SMALL = 12, SORTS = 4 };

enum { MOVED_PROOF_AT = 16, YES_AT = 48, PERSON_AT = 124, CORNER_AT = 128, SHARE_AT = 130, RULE_AT = 132 };

enum { FROM_AT = 134, TO_AT, WHY_AT, BY_AT };

enum { KNOWN_YES_AT = 16, KNOWN_PROOF_AT = 32, KNOWN_STATE_AT = 72 };

enum { ANSWER_LINES_AT = 40, TAKEN_AT = 44, LEFT_OUT_AT = 48, GONE_AT = 56, ANSWER_WHAT_AT = 60, RESULT_AT = 61, REASON_AT = 62 };

enum { ROW_RUNS_AT = 32, ROW_WAIT_AT = 24, ROW_WAIT_TIMED_AT = 64 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char room[BOOK_KIT_BYTES];
static book_kit_record record;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t number_at(uint32_t place, uint32_t width) {
    uint64_t number = 0;
    for (uint32_t index = width; index > 0; index--) number = number << 8 | record.bytes[place + index - 1];
    return number;
}

static bool digest_at(uint32_t place) {
    return (number_at(place, 8) | number_at(place + 8, 8) | number_at(place + 16, 8) | number_at(place + 24, 8)) != 0;
}

static ev_bytes behind(uint32_t fixed, uint32_t missing) {
    uint32_t length = record.length - fixed - missing;
    unsigned char *start = room + BOOK_KIT_BYTES - length;
    if (length != 0) memcpy(start, record.bytes + fixed, length);
    return (ev_bytes){.bytes = start, .len = length};
}

static bool list_may(uint8_t from, uint8_t next) {
    bool comes_back = from == BOOK_DRAWN && next == BOOK_ALWAYS;
    return from != next && next != BOOK_DRAWN && !comes_back;
}

static bool move_wanted(uint8_t why, uint8_t from, uint8_t next) {
    uint8_t wanted_from = why == BOOK_MOVED_QUIET ? BOOK_ALWAYS : BOOK_DRAWN;
    if (why == BOOK_MOVED_LIST) return list_may(from, next);
    if (why == BOOK_MOVED_TRIAL_GOOD) wanted_from = BOOK_TRIAL;
    bool is_drawn = why == BOOK_MOVED_QUIET || why == BOOK_MOVED_OTHER_SHARE;
    return from == wanted_from && next == (is_drawn ? BOOK_DRAWN : BOOK_ALWAYS);
}

static uint8_t by_wanted(uint8_t why) {
    if (why == BOOK_MOVED_LIST) return BOOK_BY_LIST;
    return why == BOOK_MOVED_SET_BACK ? BOOK_BY_HAND : BOOK_BY_RULE;
}

static void check_moved(void) {
    uint8_t why = record.bytes[WHY_AT];
    uint8_t next = record.bytes[TO_AT];
    if (!book_kit_is_sound(&record)) return;
    require(move_wanted(why, record.bytes[FROM_AT], next) && record.bytes[BY_AT] == by_wanted(why));
    require((next == BOOK_REMOVED) == digest_at(MOVED_PROOF_AT) && (next != BOOK_REMOVED || number_at(YES_AT, 8) != 0));
    require((next == BOOK_REMOVED) == (number_at(SHARE_AT, 2) == 0) && (next == BOOK_DRAWN) == (number_at(CORNER_AT, 2) != 0));
    require((number_at(RULE_AT, 2) != 0) == (by_wanted(why) == BOOK_BY_RULE));
    require(number_at(PERSON_AT, 4) == 0 || why == BOOK_MOVED_SET_BACK);
}

static void check_known(void) {
    book_known known;
    memcpy(&known, record.bytes, sizeof known);
    ev_bytes name = behind(sizeof known, 0);
    uint8_t state = record.bytes[KNOWN_STATE_AT];
    bool is_proven = number_at(KNOWN_YES_AT, 8) != 0 && digest_at(KNOWN_PROOF_AT);
    require((book_state_listed(&known) == BOOK_REMOVED) == (state == BOOK_REMOVED && is_proven));
    if (!book_known_sound(&known, name)) return;
    require(state != BOOK_REMOVED || is_proven);
    require(!book_known_sound(&known, behind(sizeof known, 1)));
}

static void check_counted(void) {
    book_counted counted;
    memcpy(&counted, record.bytes, sizeof counted);
    if (!book_counted_sound(&counted, behind(sizeof counted, 0))) return;
    require(!book_counted_sound(&counted, behind(sizeof counted, BOOK_COUNTED_ROW_BYTES)));
    uint64_t before = 0;
    for (uint32_t place = sizeof counted; place < record.length; place += BOOK_COUNTED_ROW_BYTES) {
        uint64_t check = number_at(place, 8);
        uint64_t timed = number_at(place + ROW_WAIT_TIMED_AT, 4);
        require(check != 0 && check >= before);
        require(timed <= number_at(place + ROW_RUNS_AT, 4) && timed <= number_at(place + ROW_WAIT_AT, 8));
        before = check;
    }
}

static void check_answered(void) {
    if (!book_kit_is_sound(&record)) return;
    uint64_t together = number_at(TAKEN_AT, 4) + number_at(LEFT_OUT_AT, 4);
    require(together <= number_at(ANSWER_LINES_AT, 4));
    require((record.bytes[RESULT_AT] == BOOK_LIST_REFUSED) == (record.bytes[REASON_AT] != 0));
    require(record.bytes[RESULT_AT] == BOOK_LIST_TAKEN || record.bytes[REASON_AT] == BOOK_REASON_NO_TEXT || together == 0);
    require(number_at(GONE_AT, 4) == 0 || record.bytes[ANSWER_WHAT_AT] == BOOK_LIST_CHECKS);
}

static void check_tails(void) {
    book_gone gone;
    book_looked looked;
    book_corner corner;
    memcpy(&gone, record.bytes, sizeof gone);
    memcpy(&looked, record.bytes, sizeof looked);
    memcpy(&corner, record.bytes, sizeof corner);
    if (record.entry == BOOK_KIT_GONE && book_gone_sound(&gone, behind(sizeof gone, 0))) {
        require(!book_gone_sound(&gone, behind(sizeof gone, BOOK_GONE_ROW_BYTES)));
    }
    if (record.entry == BOOK_KIT_LOOKED && book_looked_sound(&looked, behind(sizeof looked, 0))) {
        require(looked.held <= looked.looked && record.length == sizeof looked + looked.held * sizeof(book_held_row));
        require(looked.held == 0 || !book_looked_sound(&looked, behind(sizeof looked, BOOK_HELD_ROW_BYTES)));
    }
    if (record.entry == BOOK_KIT_CORNER && book_corner_sound(&corner, behind(sizeof corner, 0))) {
        require((corner.corner == BOOK_WHOLE_TREE) == (corner.path_bytes == 1 && record.bytes[sizeof corner] == '.'));
    }
}

static void change(const uint8_t *data, size_t size) {
    for (size_t start = 0; start + CHANGE_BYTES <= size; start += CHANGE_BYTES) {
        size_t place = (data[start] + (size_t)PLACES * data[start + 1]) % record.length;
        record.bytes[place] = data[start + 2];
    }
}

static void change_codes(const uint8_t *data, size_t size) {
    uint32_t end = book_kit_layouts[record.entry].fixed_bytes;
    uint32_t reach = end < CODES ? end : CODES;
    for (size_t start = 0; start + 2 <= size; start += 2) record.bytes[end - 1 - data[start] % reach] = data[start + 1] % SMALL;
}

static void clear_fields(const uint8_t *data, size_t size) {
    const book_kit_layout *layout = &book_kit_layouts[record.entry];
    for (size_t index = 0; index < size; index++) {
        const book_kit_field *field = &layout->fields[data[index] % layout->field_count];
        memset(record.bytes + field->offset, 0, (size_t)book_kit_width(field->scalar) * field->count);
    }
}

static void take_any(const uint8_t *data, size_t size, uint32_t entry) {
    size_t given = size < BOOK_KIT_BYTES ? size : BOOK_KIT_BYTES;
    memset(&record, 0, sizeof record);
    record.entry = entry;
    if (given != 0) memcpy(record.bytes, data, given);
    while (record.length < given) record.length++;
}

static void check_record(void) {
    if (record.length < book_kit_layouts[record.entry].fixed_bytes) return;
    (void)book_kit_is_sound(&record);
    if (!book_kit_is_valid(&record)) return;
    if (record.entry == BOOK_KIT_KNOWN) check_known();
    if (record.entry == BOOK_KIT_COUNTED) check_counted();
    if (record.entry == BOOK_KIT_MOVED) check_moved();
    if (record.entry == BOOK_KIT_LIST_ANSWERED) check_answered();
    check_tails();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if (data[0] % SORTS != 0) {
        require(book_kit_read(core_str_from_cstr(book_kit_good[data[1] % BOOK_KIT_GOOD]), &record));
        require(book_kit_is_valid(&record) && book_kit_is_sound(&record));
        if (data[0] % SORTS == 1) change(data + 2, size - 2);
        if (data[0] % SORTS == 2) change_codes(data + 2, size - 2);
        if (data[0] % SORTS == 3) clear_fields(data + 2, size - 2);
    } else {
        take_any(data + 2, size - 2, data[1] % BOOK_KIT_ENTRIES);
    }
    check_record();
    return 0;
}

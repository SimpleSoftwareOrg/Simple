#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = BUILDWORK_KIT_BYTES, SCRATCH = 4096, CHANGE_BYTES = 3, PLACES = 256, CODES = 20, SMALL = 8 };

enum { VERDICT_AT = 235, MADE_AT = 239, RED_AT = 200, REQUIRED_AT = 192, COVERED_AT = 196, REASON_AT = 236, FAULT_AT = 240, CLASS_AT = 238, USE_AT = 242 };

enum { KEY_AT = 0, ANSWER_AT = 32, ENGINE_AT = 96, IMAGE_AT = 128, STORED_AT = 208, LEVEL_AT = 237, FRESH_AT = 243, TRIES_AT = 244, FIRST_RED_AT = 220 };

enum { WORKSPACE_AT = 160, SERVES_AT = 192, KIND_AT = 238, ASKED_USE_AT = 239, PART_AT = 241, PARTS_AT = 242, WHY_AT = 243, HELPS_AT = 246 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char room[ROOM];
static char work_room[SCRATCH];
static buildwork_kit_record record;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t number_at(uint32_t place, uint32_t width) {
    uint64_t number = 0;
    for (uint32_t index = width; index > 0; index--) number = number << 8 | record.bytes[place + index - 1];
    return number;
}

static ev_bytes behind(uint32_t fixed, uint32_t missing) {
    uint32_t length = record.length - fixed - missing;
    unsigned char *start = room + ROOM - length;
    if (length != 0) memcpy(start, record.bytes + fixed, length);
    return (ev_bytes){.bytes = start, .len = length};
}

static void check_asked(void) {
    buildwork_asked asked;
    core_buf_t scratch;
    memcpy(&asked, record.bytes, sizeof asked);
    ev_bytes text = behind(sizeof asked, 0);
    require(core_buf_init(&scratch, work_room, sizeof work_room));
    (void)buildwork_text_fits(&asked, (core_str_t){(const char *)text.bytes, text.len}, &scratch);
    if (!buildwork_asked_sound(&asked)) return;
    bool of_workspace = record.bytes[WHY_AT] <= 4 || record.bytes[WHY_AT] == 6;
    require((number_at(WORKSPACE_AT, 8) != 0) == of_workspace);
    require(record.bytes[HELPS_AT] == 0 || number_at(SERVES_AT, 8) != 0);
    require((record.bytes[PARTS_AT] > 1) == (record.bytes[HELPS_AT] == 2) && record.bytes[PART_AT] <= record.bytes[PARTS_AT]);
    require(record.bytes[ASKED_USE_AT] != 2 || record.bytes[KIND_AT] == 2 || record.bytes[KIND_AT] == 3);
}

static bool green_wanted(void) {
    bool whole = number_at(REQUIRED_AT, 4) != 0 && number_at(REQUIRED_AT, 4) == number_at(COVERED_AT, 4);
    bool clean = number_at(RED_AT, 4) == 0 && record.bytes[REASON_AT] == 0 && record.bytes[FAULT_AT] == 0;
    return whole && clean && (record.bytes[USE_AT] == 1 || record.bytes[CLASS_AT] == 2) && record.bytes[MADE_AT] < 4;
}

static bool digest_at(uint32_t place) {
    return (number_at(place, 8) | number_at(place + 8, 8) | number_at(place + 16, 8) | number_at(place + 24, 8)) != 0;
}

static bool green_by_engine(void) {
    bool named = digest_at(KEY_AT) && digest_at(ENGINE_AT) && digest_at(IMAGE_AT);
    bool now = record.bytes[MADE_AT] != 1 || (digest_at(ANSWER_AT) && record.bytes[TRIES_AT] != 0);
    bool built = record.bytes[FRESH_AT] == 0 || number_at(STORED_AT, 4) == 0;
    return named && now && built && record.bytes[LEVEL_AT] != 0 && record.bytes[CLASS_AT] != 0;
}

static bool codes_wanted(void) {
    static const uint8_t most[] = {4, 13, 3, 2, 4, 6, 4, 2};
    for (uint32_t place = 0; place < sizeof most; place++) {
        if (record.bytes[VERDICT_AT + place] > most[place]) return false;
    }
    return true;
}

static bool red_has_a_time(void) {
    return record.bytes[VERDICT_AT] != 2 || record.bytes[MADE_AT] != 1 || number_at(FIRST_RED_AT, 4) != 0;
}

static void check_answered(void) {
    buildwork_answered answered;
    memcpy(&answered, record.bytes, sizeof answered);
    bool sound = buildwork_answered_sound(&answered, behind(sizeof answered, 0));
    uint8_t shown = buildwork_verdict_shown(&answered);
    require(answered.reds == 0 || !buildwork_answered_sound(&answered, behind(sizeof answered, BUILDWORK_RED_BYTES)));
    require(!sound || (shown == record.bytes[VERDICT_AT] && codes_wanted()));
    require(shown != BUILDWORK_GREEN || codes_wanted());
    require(!sound || red_has_a_time());
    require(shown != BUILDWORK_GREEN || (green_wanted() && green_by_engine()));
    require(shown != BUILDWORK_GREEN || buildwork_answered_sound(&answered, (ev_bytes){.bytes = record.bytes, .len = 0}));
}

static void check_proof(void) {
    buildwork_proof_asked proof;
    memcpy(&proof, record.bytes, sizeof proof);
    ev_bytes rows = behind(sizeof proof, 0);
    bool sound = buildwork_proof_asked_sound(&proof, rows);
    require(!sound || rows.len == proof.rows * sizeof(buildwork_proof_row));
    require(proof.rows == 0 || !buildwork_proof_asked_sound(&proof, behind(sizeof proof, BUILDWORK_PROOF_ROW_BYTES)));
}

static void change(const uint8_t *data, size_t size) {
    for (size_t start = 0; start + CHANGE_BYTES <= size; start += CHANGE_BYTES) {
        size_t place = (data[start] + (size_t)PLACES * data[start + 1]) % record.length;
        record.bytes[place] = data[start + 2];
    }
}

static void change_codes(const uint8_t *data, size_t size) {
    uint32_t end = buildwork_library.entries[record.entry]->fixed_bytes;
    for (size_t start = 0; start + 2 <= size; start += 2) record.bytes[end - 1 - data[start] % CODES] = data[start + 1] % SMALL;
}

static void take_any(const uint8_t *data, size_t size, uint32_t entry) {
    size_t given = size < BUILDWORK_KIT_BYTES ? size : BUILDWORK_KIT_BYTES;
    memset(&record, 0, sizeof record);
    record.entry = entry;
    memcpy(record.bytes, data, given);
    while (record.length < given) record.length++;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if (data[0] % 4 != 0) {
        require(buildwork_kit_read(core_str_from_cstr(buildwork_kit_good[data[1] % BUILDWORK_KIT_GOOD]), &record));
        require(buildwork_kit_is_valid(&record) && buildwork_kit_is_sound(&record));
        if (data[0] % 2 == 0) change(data + 2, size - 2);
        if (data[0] % 2 != 0) change_codes(data + 2, size - 2);
    } else {
        take_any(data + 2, size - 2, data[1] % BUILDWORK_KIT_ENTRIES);
    }
    if (evcat_layout(buildwork_library.entries[record.entry], record.bytes, record.length) != EVCAT_VALID) return 0;
    (void)buildwork_kit_is_sound(&record);
    if (record.entry == BUILDWORK_KIT_ASKED) check_asked();
    if (record.entry == BUILDWORK_KIT_ANSWERED) check_answered();
    if (record.entry == BUILDWORK_KIT_PROOF_ASKED) check_proof();
    return 0;
}

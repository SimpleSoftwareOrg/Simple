#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/src/buildwork_rules.h"

typedef struct code_range {
    uint8_t low;
    uint8_t high;
} code_range;

static const code_range ranges[BUILDWORK_CODES] = {
    [BUILDWORK_CODE_VERDICT] = {BUILDWORK_GREEN, BUILDWORK_MACHINE_FAULT},
    [BUILDWORK_CODE_REASON] = {0, BUILDWORK_REASON_NOT_FRESH},
    [BUILDWORK_CODE_LEVEL] = {0, BUILDWORK_LEVEL_CLEAN_MACHINE},
    [BUILDWORK_CODE_CLASS] = {0, BUILDWORK_CLASS_JUDGE},
    [BUILDWORK_CODE_MADE] = {BUILDWORK_MADE_NOW, BUILDWORK_MADE_BY_NOBODY},
    [BUILDWORK_CODE_FAULT] = {0, BUILDWORK_FAULT_TIME_OVER},
    [BUILDWORK_CODE_KIND] = {BUILDWORK_KIND_FOLDER, BUILDWORK_KIND_REQUIRED},
    [BUILDWORK_CODE_USE] = {BUILDWORK_USE_LOOK, BUILDWORK_USE_LAND},
    [BUILDWORK_CODE_WHY] = {BUILDWORK_WHY_FOLDERS, BUILDWORK_WHY_PERSON},
    [BUILDWORK_CODE_STATUS] = {BUILDWORK_STATUS_NOT_SAID, BUILDWORK_STATUS_OF_GATE},
};

bool buildwork_code_known(buildwork_code code, uint8_t value) {
    if ((uint32_t)code >= BUILDWORK_CODES) return false;
    return value >= ranges[code].low && value <= ranges[code].high;
}

static bool codes_known(const buildwork_answered *answered) {
    const uint8_t values[BUILDWORK_CODE_STATUS] = {
        [BUILDWORK_CODE_VERDICT] = answered->verdict, [BUILDWORK_CODE_REASON] = answered->reason,
        [BUILDWORK_CODE_LEVEL] = answered->level, [BUILDWORK_CODE_CLASS] = answered->engine_class,
        [BUILDWORK_CODE_MADE] = answered->made, [BUILDWORK_CODE_FAULT] = answered->fault,
        [BUILDWORK_CODE_KIND] = answered->kind, [BUILDWORK_CODE_USE] = answered->use,
        [BUILDWORK_CODE_WHY] = answered->why,
    };
    for (uint32_t code = 0; code < BUILDWORK_CODE_STATUS; code++) {
        if (values[code] < ranges[code].low || values[code] > ranges[code].high) return false;
    }
    return true;
}

static bool all_covered(const buildwork_answered *answered) {
    uint64_t with_result = (uint64_t)answered->ran + answered->stored;
    return answered->required != 0 && answered->covered == answered->required && with_result >= answered->covered;
}

static bool green_sound(const buildwork_answered *answered) {
    bool judged = answered->use != BUILDWORK_USE_LAND || answered->engine_class == BUILDWORK_CLASS_JUDGE;
    bool by_engine = answered->level != 0 && answered->engine_class != 0;
    return answered->red == 0 && answered->reds == 0 && all_covered(answered) && judged && by_engine;
}

static bool verdict_sound(const buildwork_answered *answered) {
    if ((answered->reason != 0) != (answered->verdict == BUILDWORK_NOT_PROVEN)) return false;
    if ((answered->fault != 0) != (answered->verdict == BUILDWORK_MACHINE_FAULT)) return false;
    if (answered->verdict == BUILDWORK_GREEN) return green_sound(answered);
    return answered->verdict != BUILDWORK_RED || (answered->red != 0 && answered->required != 0);
}

void buildwork_count_reds(buildwork_answered *answered, uint32_t red, uint32_t named) {
    answered->red = red;
    answered->reds = 0;
    while (answered->reds < named && answered->reds < BUILDWORK_REDS_MOST) answered->reds++;
}

static bool now_sound(const buildwork_answered *answered) {
    if (!buildwork_digest_set(answered->answer) || answered->level == 0 || answered->engine_class == 0) return false;
    if (answered->verdict == BUILDWORK_RED && answered->first_red_ms == 0) return false;
    return answered->tries != 0 && answered->fault <= BUILDWORK_FAULT_SAID_BY_ENGINE;
}

static bool from_book_sound(const buildwork_answered *answered) {
    if (answered->verdict != BUILDWORK_GREEN && answered->verdict != BUILDWORK_RED) return false;
    if (answered->fresh != 0 || answered->tries != 0 || answered->ran != 0 || answered->peak_bytes != 0) return false;
    if (answered->first_red_ms != 0 || answered->ended_ms != 0 || answered->waited_ms != UINT32_MAX) return false;
    return answered->stored == answered->covered;
}

static bool of_parts_sound(const buildwork_answered *answered) {
    if (buildwork_digest_set(answered->answer) || buildwork_digest_set(answered->details)) return false;
    return answered->tries == 0 && answered->use == BUILDWORK_USE_LAND;
}

static bool by_nobody_sound(const buildwork_answered *answered) {
    uint64_t counts = answered->peak_bytes | answered->required | answered->covered | answered->red | answered->ran | answered->stored;
    uint32_t others = answered->touched | answered->first_red_ms | answered->ended_ms | answered->reds;
    uint32_t bytes = answered->checks | answered->level | answered->engine_class | answered->machine;
    if (buildwork_digest_set(answered->answer) || buildwork_digest_set(answered->details)) return false;
    if (counts != 0 || others != 0 || bytes != 0 || answered->waited_ms != UINT32_MAX) return false;
    return answered->fault != BUILDWORK_FAULT_SAID_BY_ENGINE || answered->tries == 0;
}

static bool made_sound(const buildwork_answered *answered) {
    if ((answered->repeats != 0) != (answered->made == BUILDWORK_MADE_FROM_BOOK)) return false;
    if (answered->made == BUILDWORK_MADE_NOW) return now_sound(answered);
    if (answered->made == BUILDWORK_MADE_FROM_BOOK) return from_book_sound(answered);
    return answered->made == BUILDWORK_MADE_OF_PARTS ? of_parts_sound(answered) : by_nobody_sound(answered);
}

static bool judged_before_the_store(uint8_t reason) {
    bool foreign = reason >= BUILDWORK_REASON_OTHER_IMAGE && reason <= BUILDWORK_REASON_OTHER_CLASS;
    return foreign || reason == BUILDWORK_REASON_NOTHING_REQUIRED;
}

static bool fresh_sound(const buildwork_answered *answered) {
    if (answered->fresh == 0 || answered->stored == 0) return true;
    if (answered->made == BUILDWORK_MADE_OF_PARTS) return answered->verdict != BUILDWORK_GREEN;
    return answered->reason == BUILDWORK_REASON_NOT_FRESH || judged_before_the_store(answered->reason);
}

static bool fields_sound(const buildwork_answered *answered) {
    if (!codes_known(answered) || !buildwork_digest_set(answered->key)) return false;
    if (!buildwork_digest_set(answered->engine) || !buildwork_digest_set(answered->image)) return false;
    return verdict_sound(answered) && made_sound(answered) && fresh_sound(answered);
}

uint8_t buildwork_verdict_shown(const buildwork_answered *answered) {
    if (!buildwork_code_known(BUILDWORK_CODE_VERDICT, answered->verdict)) return BUILDWORK_NOT_KNOWN;
    if (answered->verdict != BUILDWORK_GREEN) return answered->verdict;
    return fields_sound(answered) ? BUILDWORK_GREEN : BUILDWORK_NOT_KNOWN;
}

static buildwork_red red_at(ev_bytes reds, uint32_t place) {
    buildwork_red red;
    memcpy(&red, reds.bytes + (size_t)place * sizeof red, sizeof red);
    return red;
}

static bool stands_before(ev_bytes reds, uint32_t place, const buildwork_red *red) {
    for (uint32_t index = 0; index < place; index++) {
        buildwork_red other = red_at(reds, index);
        if (other.check == red->check && other.status == red->status) return true;
    }
    return false;
}

static bool red_sound(const buildwork_red *red, uint8_t machine) {
    if (red->check == 0 || !buildwork_code_known(BUILDWORK_CODE_STATUS, red->status) || red->modes > BUILDWORK_MODES_ALL) return false;
    if (red->status == BUILDWORK_STATUS_OF_GATE && red->modes != 0) return false;
    return machine == 0 || red->machine == 0 || red->machine == machine;
}

static bool reds_sound(const buildwork_answered *answered, ev_bytes reds) {
    if (answered->reds > BUILDWORK_REDS_MOST || answered->reds > answered->red) return false;
    if (reds.len != answered->reds * sizeof(buildwork_red)) return false;
    for (uint32_t place = 0; place < answered->reds; place++) {
        buildwork_red red = red_at(reds, place);
        if (!red_sound(&red, answered->machine) || stands_before(reds, place, &red)) return false;
    }
    return true;
}

bool buildwork_answered_sound(const buildwork_answered *answered, ev_bytes reds) {
    return fields_sound(answered) && reds_sound(answered, reds);
}

#include "lib/ds/freshrule/tests/freshrule_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static bool same(const buildask_digest *left, const buildask_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

static freshrule_said said_of(char letter) {
    if (letter == 'g') return FRESHRULE_GREEN;
    return letter == 'r' ? FRESHRULE_RED : FRESHRULE_NO_RESULT;
}

static freshrule_list list_of(freshrule_target *rows, const char *word) {
    freshrule_list list = {rows, 0};
    while (list.count < FRESHRULE_KIT_ROWS && word[list.count] != '\0') {
        rows[list.count] = (freshrule_target){(list.count + 1u) * 10u, said_of(word[list.count])};
        list.count++;
    }
    return list;
}

static freshrule_build build_of(freshrule_target *rows, const char *word) {
    return (freshrule_build){
        .list = list_of(rows, word),
        .tree = freshrule_kit_digest(1),
        .engine = freshrule_kit_digest(FRESHRULE_KIT_ENGINE),
        .image = freshrule_kit_digest(FRESHRULE_KIT_IMAGE),
    };
}

buildask_digest freshrule_kit_digest(uint8_t seed) {
    return (buildask_digest){{seed}};
}

freshrule_past freshrule_kit_past(uint64_t trusted, uint32_t nights_not_done) {
    return (freshrule_past){
        .trusted = trusted,
        .engine = freshrule_kit_digest(FRESHRULE_KIT_ENGINE),
        .image = freshrule_kit_digest(FRESHRULE_KIT_IMAGE),
        .nights_not_done = nights_not_done,
    };
}

freshrule_proof freshrule_kit_proof(uint64_t answer, uint8_t engine, uint8_t image) {
    return (freshrule_proof){answer, freshrule_kit_digest(engine), freshrule_kit_digest(image)};
}

void freshrule_kit_night(freshrule_kit *kit, const char *fresh, const char *stored) {
    memset(kit, 0, sizeof *kit);
    kit->night.fresh = build_of(kit->fresh, fresh);
    kit->night.stored = build_of(kit->stored, stored);
    kit->night.fresh_verdict = BUILDASK_GREEN;
    kit->night.oldest_answer = FRESHRULE_KIT_OLDEST;
}

void freshrule_kit_run(freshrule_kit *kit, const char *word) {
    uint32_t place = kit->night.run_count;
    if (place >= FRESHRULE_RUNS) return;
    kit->night.runs[place] = list_of(kit->runs[place], word);
    kit->night.run_count++;
}

bool freshrule_kit_same_past(const freshrule_past *left, const freshrule_past *right) {
    if (left->trusted != right->trusted || left->nights_not_done != right->nights_not_done) return false;
    return same(&left->engine, &right->engine) && same(&left->image, &right->image);
}

bool freshrule_kit_same_doubt(const freshrule_doubt *left, const freshrule_doubt *right) {
    return left->from == right->from && same(&left->engine, &right->engine) && same(&left->image, &right->image);
}

bool freshrule_kit_no_doubt(const freshrule_result *result) {
    static const freshrule_doubt none;
    return freshrule_kit_same_doubt(&result->doubt, &none);
}

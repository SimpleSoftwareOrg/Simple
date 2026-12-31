#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"

#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { BENCH_ROOM = 256, BENCH_NAME = 3 };

static picture_people_state bench_state;
static int64_t bench_time_us;
static uint64_t bench_seq;
static _Alignas(8) unsigned char bench_payload[BENCH_ROOM];

void picture_people_bench_open(void) {
    memset(&bench_state, 0, sizeof bench_state);
    bench_seq = 0;
    bench_time_us = 1000;
}

const picture_people_state *picture_people_bench_state(void) {
    return &bench_state;
}

const picture_people_book *picture_people_bench_book(void) {
    return &bench_state.book;
}

void picture_people_bench_time(int64_t time_us) {
    bench_time_us = time_us;
}

bool picture_people_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    const ev_selector *selector = &picture_people_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = ++bench_seq, .time_us = bench_time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind != kind || length < fold->least) continue;
        fold->fold(&bench_state.book, &head, payload);
        return true;
    }
    return false;
}

static void fold_or_stop(uint16_t kind, const void *payload, uint32_t length) {
    if (!picture_people_bench_fold(kind, payload, length)) abort();
}

static void bench_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    size_t length = strlen(tail);
    memcpy(bench_payload, fixed, fixed_bytes);
    memcpy(bench_payload + fixed_bytes, tail, length);
    fold_or_stop(kind, bench_payload, fixed_bytes + testfit_u32(length));
}

void picture_people_bench_added(uint32_t person, const char *email) {
    static char tail[BENCH_ROOM];
    size_t length = strlen(email);
    people_added event = {.person = person, .name_bytes = BENCH_NAME, .email_bytes = testfit_u16(length)};
    memcpy(tail, "Ada", BENCH_NAME);
    memcpy(tail + BENCH_NAME, email, length + 1);
    bench_tail(PICTURES_FOREIGN_PEOPLE_ADDED, &event, sizeof event, tail);
}

void picture_people_bench_email(uint32_t person, const char *email) {
    size_t length = strlen(email);
    people_email_set event = {.person = person, .email_bytes = testfit_u16(length)};
    bench_tail(PICTURES_FOREIGN_PEOPLE_EMAIL_SET, &event, sizeof event, email);
}

void picture_people_bench_removed(uint32_t person) {
    people_removed event = {.person = person};
    fold_or_stop(PICTURES_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

void picture_people_bench_approver(uint32_t person, uint8_t enabled) {
    editorial_posting_approver_set event = {.person = person, .enabled = enabled};
    fold_or_stop(PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, &event, sizeof event);
}

void picture_people_bench_editor(uint32_t person, uint8_t role) {
    editorial_posting_editor_set event = {.person = person, .role = role};
    fold_or_stop(PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
}

uint32_t picture_people_bench_right(const char *email, uint32_t *person) {
    size_t length = strlen(email);
    core_str_t text = {.ptr = email, .len = testfit_u32(length)};
    return picture_people_right(&bench_state.book, text, person);
}

#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/run_yes/tests/run_yes_bench.h"

enum { YES_FUZZ_EVENTS = 60, YES_FUZZ_KINDS = 7, YES_FUZZ_PLAN = 10 };

typedef struct yes_fuzz_model {
    int64_t clock_s;
    int64_t until_s;
    uint64_t asked;
    uint32_t run_id;
    uint32_t run_of_yes;
    uint8_t plan;
    uint8_t own_test;
    uint8_t valid;
    uint8_t fault;
    uint8_t running;
} yes_fuzz_model;

static yes_fuzz_model model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void yes_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void yes_fuzz_load(uint8_t choice) {
    model.plan = (uint8_t)(YES_FUZZ_PLAN + ((choice & 3u) == 0u ? 10 : 0));
    model.own_test = (choice >> 2u) % 3u;
    yes_fuzz_require(yes_plan(model.plan, model.own_test));
}

static void yes_fuzz_spoil(work_run_yes_set *event, uint8_t fault) {
    uint8_t *const hashes[] = {event->plan_hash, event->site_hash, event->text_hash, event->site_key};
    if (fault >= 1u && fault <= 4u) hashes[fault - 1u][31] ^= 1u;
    if (fault >= 5u && fault <= 8u) memset(hashes[fault - 5u], 0, WORK_HASH_BYTES);
    if (fault == 9u) event->sender = WORK_SENT_BY_CLUB;
    if (fault == 10u) event->person_id = 0u;
    if (fault == 11u) event->end_time_us = event->given_time_us + (int64_t)(WORK_YES_HOST_MOST_S + 1) * yes_second;
    if (fault == 12u) event->given_time_us += (model.clock_s + 1) * yes_second;
}

static void yes_fuzz_give(uint8_t choice) {
    work_run_yes_set event = yes_event();
    uint8_t fault = choice % 32u;
    event.end_time_us = yes_now + (6 + (choice >> 5u) * 198) * yes_second;
    if (fault == 12u) event.end_time_us += (model.clock_s + 1) * yes_second;
    yes_fuzz_spoil(&event, fault);
    yes_fuzz_require(yes_give(&event, model.clock_s));
    if (model.valid != 0u && model.running != 0u && model.run_of_yes == model.run_id) return;
    model.valid = fault < 5u || fault > 12u;
    model.fault = fault < 5u ? fault : 0u;
    model.until_s = (event.end_time_us - yes_now) / yes_second;
    model.run_of_yes = 0u;
}

static void yes_fuzz_take_back(uint8_t choice) {
    const work_run_yes_set event = {.sender = choice % 4u};
    yes_fuzz_require(yes_give(&event, model.clock_s));
    model.valid = 0u;
}

static bool yes_fuzz_holds(const work_yes_wanted *question) {
    const work_yes_wanted good = yes_question(question->request_num);
    if (model.plan != YES_FUZZ_PLAN || model.own_test != 1u || model.valid == 0u || model.fault != 0u) return false;
    if (model.clock_s < 0 || model.clock_s >= model.until_s) return false;
    return memcmp(question->text_hash, good.text_hash, WORK_HASH_BYTES) == 0 && question->site_id == good.site_id;
}

static void yes_fuzz_start(void) {
    work_yes_wanted question = yes_question(0u);
    const run_yes_start start = {.plan_hash = question.plan_hash, .site_hash = question.site_hash, .text_hash = question.text_hash,
                                 .time_us = yes_now + model.clock_s * yes_second, .site_id = question.site_id};
    bool allowed = run_yes_start_problem(&yes_storage, &start) == WORK_YES_WHY_NONE;
    if (model.running != 0u) return;
    yes_fuzz_require(allowed == (yes_fuzz_holds(&question) && model.run_of_yes == 0u));
    if (!allowed) return;
    model.run_id++;
    model.running = 1u;
    model.run_of_yes = model.run_id;
    yes_fuzz_require(yes_run_starts(model.run_id));
}

static void yes_fuzz_ask(uint8_t choice) {
    work_yes_answered answer;
    uint64_t number = model.asked + (choice & 7u);
    work_yes_wanted question = yes_question(number);
    question.run_id = model.run_id + ((choice & 0xf0u) == 0x10u ? 1u : 0u);
    if ((choice & 0xf0u) == 0x20u) question.site_id++;
    if ((choice & 0xf0u) == 0x30u) question.text_hash[choice & 7u] ^= 1u;
    uint32_t found = yes_ask(&question, model.clock_s, &answer);
    bool heard = number > model.asked && model.running != 0u && question.run_id == model.run_id;
    yes_fuzz_require(found == (heard ? 1u : 0u));
    if (!heard) return;
    model.asked = number;
    yes_fuzz_require(answer.request_num == number && answer.run_id == model.run_id);
    yes_fuzz_require((answer.yes != 0u) == (answer.why == WORK_YES_WHY_NONE));
    yes_fuzz_require((answer.yes != 0u) == (yes_fuzz_holds(&question) && model.run_of_yes == model.run_id));
}

static void yes_fuzz_end(void) {
    if (model.running == 0u) return;
    yes_fuzz_require(yes_run_ends(model.run_id));
    model.running = 0u;
}

static void yes_fuzz_send(uint8_t kind, uint8_t choice) {
    switch (kind % YES_FUZZ_KINDS) {
    case 0: yes_fuzz_load(choice); break;
    case 1: yes_fuzz_give(choice); break;
    case 2: yes_fuzz_take_back(choice); break;
    case 3: yes_fuzz_start(); break;
    case 4: yes_fuzz_ask(choice); break;
    case 5: yes_fuzz_end(); break;
    default: model.clock_s = (int64_t)choice * 6 - 60; break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) return 0;
    memset(&model, 0, sizeof model);
    model.plan = YES_FUZZ_PLAN;
    model.own_test = data[0] & 1u;
    yes_fuzz_require(yes_open(model.own_test));
    for (size_t offset = 1u; offset + 2u <= size && offset < 2u * YES_FUZZ_EVENTS; offset += 2u) {
        yes_fuzz_send(data[offset], data[offset + 1u]);
    }
    return 0;
}

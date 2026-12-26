#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landslow/landslow.h"
#include "lib/ds/landslow/tests/landslow_kit.h"

enum { TIMES = 64, TIME_UNIT_S = 8, HEAD = 3, COUNTS = 19, LATES = 4, IN_TIME_BIT = 128, WORLD = 7, MOST_QUESTIONS = 8, BYTE_BITS = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_middle(const uint32_t *times, uint32_t count, uint32_t value) {
    uint32_t smaller = 0;
    uint32_t not_larger = 0;
    for (uint32_t index = 0; index < count; index++) {
        smaller += times[index] < value ? 1u : 0u;
        not_larger += times[index] <= value ? 1u : 0u;
    }
    return smaller <= count / 2u && not_larger > count / 2u;
}

static uint64_t plain_limit(const uint32_t *times, uint32_t count) {
    uint32_t index = 0;
    uint64_t limit;
    if (count < LANDSLOW_FEWEST_TIMES) return LANDSLOW_MOST_S;
    while (index < count && !is_middle(times, count, times[index])) index++;
    require(index < count);
    limit = (uint64_t)times[index] * LANDSLOW_FACTOR;
    if (limit < LANDSLOW_LEAST_S) return LANDSLOW_LEAST_S;
    return limit > LANDSLOW_MOST_S ? LANDSLOW_MOST_S : limit;
}

static void check_limit(const uint8_t *data, size_t size) {
    uint32_t all[TIMES] = {0};
    landslow_times times = {0};
    uint32_t count = 0;
    uint32_t first;
    while (count < size && count < TIMES) {
        all[count] = (uint32_t)data[count] * TIME_UNIT_S;
        landslow_add(&times, all[count]);
        count++;
    }
    first = count > LANDSLOW_TIMES ? count - LANDSLOW_TIMES : 0;
    require(landslow_limit(&times) == plain_limit(&all[first], count - first));
}

static landslow_seen seen_of(uint8_t byte) {
    return (landslow_seen){.late = byte % LATES, .took_s = byte, .in_time = (byte & IN_TIME_BIT) != 0};
}

static bool is_late(landslow_seen seen) {
    return seen.late > 0 && !seen.in_time;
}

static bool is_unknown(landslow_seen seen) {
    return seen.late == 0 && !seen.in_time;
}

static void check_edge(const landslow_question *question, uint32_t step) {
    require(step > 0 && step < question->count && question->steps[0].in_time);
    require(is_late(question->steps[step]) && question->steps[step - 1u].in_time);
}

static void check_found(const landslow_question *question, landslow_answer answer) {
    check_edge(question, answer.step);
    require(question->alone_step == answer.step);
    require(answer.kind == LANDSLOW_TOGETHER ? question->alone.in_time : is_late(question->alone));
    require(answer.with_s == question->steps[answer.step].took_s && answer.before_s == question->steps[answer.step - 1u].took_s);
    require(answer.alone_s == question->alone.took_s);
}

static void check_behind_two_lates(const landslow_question *question, landslow_answer answer) {
    uint32_t full = question->count - 1u;
    require(is_late(question->steps[full]) && question->steps[full].late >= LANDSLOW_LATES);
    if (answer.kind == LANDSLOW_LATEST_SLOW) {
        require(is_late(question->steps[0]));
    } else if (answer.kind == LANDSLOW_ASK_STEP) {
        require(answer.step < full && is_unknown(question->steps[answer.step]));
        require(answer.step == 0 || question->steps[0].in_time);
    } else if (answer.kind == LANDSLOW_ASK_ALONE) {
        check_edge(question, answer.step);
        require(question->alone_step != answer.step || is_unknown(question->alone));
    } else {
        check_found(question, answer);
    }
}

static void check_answer(const landslow_question *question, landslow_answer answer) {
    bool found = answer.kind == LANDSLOW_SET_ASIDE || answer.kind == LANDSLOW_TOGETHER;
    uint32_t full = question->count - 1u;
    require(found || (answer.with_s == 0 && answer.before_s == 0 && answer.alone_s == 0));
    require((answer.kind == LANDSLOW_IN_TIME) == question->steps[full].in_time);
    if (answer.kind == LANDSLOW_IN_TIME) return;
    if (answer.kind == LANDSLOW_ASK_ELSEWHERE) require(answer.step == full && question->steps[full].late == 1);
    else check_behind_two_lates(question, answer);
}

static void check_figures(const uint8_t *data, size_t size) {
    uint8_t bytes[HEAD + LANDSLOW_STEPS] = {0};
    landslow_question question = {0};
    landslow_answer answer;
    bool good;
    memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    question.count = bytes[0] % COUNTS;
    question.alone_step = bytes[1] % COUNTS;
    question.alone = seen_of(bytes[2]);
    for (uint32_t step = 0; step < LANDSLOW_STEPS; step++) question.steps[step] = seen_of(bytes[HEAD + step]);
    good = question.count >= 1 && question.count <= LANDSLOW_STEPS && !is_unknown(question.steps[question.count - 1u]);
    answer = landslow_next(&question);
    require((answer.kind != LANDSLOW_NO_QUESTION) == good);
    if (good) check_answer(&question, answer);
}

static bool bit_of(const uint8_t *bytes, uint32_t change) {
    uint32_t place = change - 1u;
    return (bytes[place / BYTE_BITS] >> (place % BYTE_BITS) & 1u) != 0;
}

static landslow_kit_world world_of(const uint8_t *bytes) {
    landslow_kit_world world = {.count = bytes[0] % LANDSLOW_STEPS + 1u};
    for (uint32_t step = 1; step < world.count; step++) {
        bool slow = bit_of(&bytes[1], step);
        bool mends = bit_of(&bytes[3], step);
        world.step_late[step] = slow || (world.step_late[step - 1u] && !mends);
        world.alone_late[step] = slow && bit_of(&bytes[5], step);
    }
    return world;
}

static void check_world(const uint8_t *data, size_t size) {
    uint8_t bytes[WORLD] = {0};
    landslow_kit_world world;
    landslow_kit_result result;
    uint32_t step;
    memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    world = world_of(bytes);
    result = landslow_kit_ask(&world);
    step = result.answer.step;
    require(result.questions <= MOST_QUESTIONS);
    require((result.answer.kind == LANDSLOW_IN_TIME) == !world.step_late[world.count - 1u]);
    if (result.answer.kind == LANDSLOW_IN_TIME) return;
    require(step > 0 && world.step_late[step] && !world.step_late[step - 1u]);
    require(result.answer.kind == (world.alone_late[step] ? LANDSLOW_SET_ASIDE : LANDSLOW_TOGETHER));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_limit(data, size);
    check_figures(data, size);
    check_world(data, size);
    return 0;
}

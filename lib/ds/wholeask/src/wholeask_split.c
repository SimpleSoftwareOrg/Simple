#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/wholeask/src/wholeask_internal.h"
#include "lib/ds/wholeask/wholeask.h"

core_str_t wholeask_next(core_str_t *list) {
    core_str_t word = {"", 0};
    core_str_halve(*list, core_str_from_cstr(" "), &word, list);
    return word;
}

uint64_t wholeask_count(core_str_t list) {
    uint64_t count = 0;
    while (list.len > 0) {
        core_str_halve(list, core_str_from_cstr(" "), NULL, &list);
        count++;
    }
    return count;
}

bool wholeask_is_whole(const buildask_question *question) {
    bool lands = question->use == BUILDASK_LAND && question->kind != BUILDASK_REQUIRED;
    return lands && question->targets.len == 0 && question->part == 1u && question->parts == 1u;
}

static bool times_fit(const wholeask_case *given) {
    uint32_t known = given->question->modes & WHOLEASK_ALL_MODES;
    for (uint32_t index = 0; index < given->count; index++) {
        const wholeask_time *time = &given->times[index];
        if (time->modes == 0 || (time->modes & ~known) != 0 || time->expected_ms > WHOLEASK_TIME_MOST_MS) return false;
    }
    return true;
}

static wholeask_rc prepare(const wholeask_case *given, wholeask_room *room) {
    core_str_t required = given->rules->required;
    uint64_t count = 0;
    if (!wholeask_is_whole(given->question)) return WHOLEASK_NOT_A_WHOLE;
    if (buildask_check(given->question, given->rules) != BUILDASK_NO_REASON) return WHOLEASK_REFUSED;
    if (required.len > WHOLEASK_LIST_BYTES) return WHOLEASK_TOO_LARGE;
    count = wholeask_count(required);
    if (count > WHOLEASK_TARGETS) return WHOLEASK_TOO_LARGE;
    if (given->count != count || !times_fit(given)) return WHOLEASK_BAD_TIMES;
    wholeask_fill(given, room);
    return WHOLEASK_CUT;
}

static size_t copy_part(const wholeask_case *given, uint32_t part, wholeask_room *room, size_t begin) {
    core_str_t rest = given->rules->required;
    size_t end = begin;
    for (uint32_t index = 0; index < given->count; index++) {
        core_str_t word = wholeask_next(&rest);
        if (room->part_of[index] != part) continue;
        if (end > begin) {
            room->lists[end] = ' ';
            end++;
        }
        memcpy(room->lists + end, word.ptr, word.len);
        end += word.len;
    }
    return end;
}

static void write_parts(const wholeask_case *given, uint32_t parts, wholeask_room *room, wholeask_cut *cut) {
    size_t begin = 0;
    memset(cut, 0, sizeof *cut);
    cut->parts = parts;
    for (uint32_t part = 0; part < parts; part++) {
        buildask_question *question = &cut->questions[part];
        size_t end = copy_part(given, part, room, begin);
        *question = *given->question;
        memset(&question->key, 0, sizeof question->key);
        question->part = part + 1u;
        question->parts = parts;
        question->targets = (core_str_t){room->lists + begin, end - begin};
        begin = end;
    }
}

wholeask_rc wholeask_split(const wholeask_case *given, uint32_t parts, wholeask_room *room, wholeask_cut *cut) {
    wholeask_rc ready = WHOLEASK_CUT;
    if (parts == 0 || parts > BUILDASK_PARTS) return WHOLEASK_BAD_PARTS;
    if (parts == 1u) {
        memset(cut, 0, sizeof *cut);
        cut->parts = 1;
        cut->questions[0] = *given->question;
        return WHOLEASK_CUT;
    }
    ready = prepare(given, room);
    if (ready != WHOLEASK_CUT) return ready;
    if (given->count < parts) return WHOLEASK_TOO_FEW;
    wholeask_deal(given, parts, room, NULL);
    write_parts(given, parts, room, cut);
    return WHOLEASK_CUT;
}

uint32_t wholeask_parts(const wholeask_case *given, uint64_t goal_ms, wholeask_room *room) {
    uint64_t least_ms = UINT64_MAX;
    uint32_t best = 1;
    if (prepare(given, room) != WHOLEASK_CUT) return 1;
    for (uint32_t parts = 1; parts <= BUILDASK_PARTS; parts++) {
        uint64_t longest_ms = 0;
        wholeask_deal(given, parts, room, &longest_ms);
        if (longest_ms <= goal_ms) return parts;
        if (longest_ms >= least_ms) continue;
        least_ms = longest_ms;
        best = parts;
    }
    return best;
}

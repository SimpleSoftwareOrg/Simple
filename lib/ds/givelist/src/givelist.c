#include "lib/ds/givelist/givelist.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { NOT_FOR_THIS = 0, NEAR, EXACT };

static uint64_t mixed(uint64_t value) {
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9u;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBu;
    return value ^ (value >> 31);
}

givelist_group givelist_group_of(uint64_t run, uint64_t seed) {
    return mixed(run + mixed(seed)) % GIVELIST_ONE_IN == 0 ? GIVELIST_CONTROL : GIVELIST_GETS;
}

static bool may_be_given(const givelist_record *record) {
    givelist_origin worst = record->kind == GIVELIST_DECISION ? GIVELIST_USER : GIVELIST_FACTORY;
    bool ours = record->origin >= GIVELIST_OWNER && record->origin <= worst;
    bool sound = record->state == GIVELIST_CHECKED && !record->contradicted && record->harmed <= record->helped;
    return ours && sound;
}

static bool is_above(core_str_t folder, core_str_t inner) {
    bool shorter = folder.len > 0 && folder.len < inner.len;
    return shorter && core_str_starts_with(inner, folder) && inner.ptr[folder.len] == '/';
}

static uint32_t nearness(core_str_t folder, core_str_t key) {
    if (key.len > 0 && core_str_eq(folder, key)) return EXACT;
    return is_above(folder, key) || is_above(key, folder) ? NEAR : NOT_FOR_THIS;
}

static uint32_t nearest(const givelist_moment *moment, core_str_t key) {
    uint32_t best = NOT_FOR_THIS;
    for (uint32_t index = 0; index < moment->folder_count; index++) {
        uint32_t rank = nearness(moment->folders[index], key);
        if (rank > best) best = rank;
    }
    return best;
}

static uint32_t rank_of(const givelist_moment *moment, const givelist_record *record) {
    bool same_error = record->key.len > 0 && core_str_eq(moment->error, record->key);
    if (moment->when == GIVELIST_AT_START && record->kind == GIVELIST_DECISION) return nearest(moment, record->key);
    if (moment->when == GIVELIST_CHECK_FAILED && record->kind == GIVELIST_CURE && same_error) return EXACT;
    return NOT_FOR_THIS;
}

static bool is_free(const givelist_record *record, const givelist_answer *answer) {
    if (record->number == 0 || record->size == 0) return false;
    if (record->size > GIVELIST_BYTES_MOST - answer->bytes) return false;
    for (uint32_t index = 0; index < answer->count; index++) {
        if (answer->numbers[index] == record->number) return false;
    }
    return true;
}

static const givelist_record *best_of(const givelist_book *book, const givelist_moment *moment, const givelist_answer *answer) {
    const givelist_record *best = NULL;
    uint32_t best_rank = NOT_FOR_THIS;
    for (uint32_t index = 0; index < book->count; index++) {
        const givelist_record *record = &book->records[index];
        uint32_t rank = is_free(record, answer) && may_be_given(record) ? rank_of(moment, record) : NOT_FOR_THIS;
        bool newer = best != NULL && rank == best_rank && record->number > best->number;
        if (rank > best_rank || newer) {
            best = record;
            best_rank = rank;
        }
    }
    return best;
}

givelist_answer givelist_choose(const givelist_book *book, const givelist_moment *moment) {
    givelist_answer answer = {.group = givelist_group_of(moment->run, moment->seed)};
    uint32_t most = moment->when == GIVELIST_CHECK_FAILED ? GIVELIST_CURES_MOST : GIVELIST_RECORDS_MOST;
    if (answer.group == GIVELIST_CONTROL) return answer;
    while (answer.count < most) {
        const givelist_record *best = best_of(book, moment, &answer);
        if (best == NULL) break;
        answer.numbers[answer.count] = best->number;
        answer.count++;
        answer.bytes += best->size;
    }
    return answer;
}

#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { CASE_BIT = 0x20, BLOCK = 64, COUNT_BLOCK = 192 };

typedef struct key_maker {
    shfind_pattern *pattern;
    size_t depth;
    size_t run_length;
    size_t best_length;
    bool plain;
    bool cut;
    bool edged;
    size_t runs;
    char run[SHFIND_KEY_ROOM];
    char best[SHFIND_KEY_ROOM];
} key_maker;

typedef struct key_probe {
    uint8_t mask;
    uint8_t value;
} key_probe;

static size_t rank_of(char byte) {
    static const char common[] = " etaoinsrlcdupm_fhgb.,;()\t\"y=v-*/>wk0x1:23'&{}[]<TSECAINROLPDMFUBH";
    uint8_t small = shfind_is_letter((uint8_t)byte) ? (uint8_t)byte | CASE_BIT : (uint8_t)byte;
    const char *found = small == 0 ? NULL : strchr(common, small);
    return found == NULL ? sizeof common : (size_t)(found - common);
}

void shfind_choose_probes(shfind_key *key) {
    key->first = 0;
    for (size_t index = 1; index < key->length; index++) {
        if (rank_of(key->text[index]) > rank_of(key->text[key->first])) key->first = index;
    }
    key->second = key->first == 0 ? key->length - 1u : 0;
    for (size_t index = 0; index < key->length; index++) {
        if (index != key->first && rank_of(key->text[index]) > rank_of(key->text[key->second])) key->second = index;
    }
}

static void end_run(key_maker *maker) {
    maker->runs += maker->run_length != 0 ? 1u : 0u;
    if (maker->run_length > maker->best_length) {
        maker->best_length = maker->run_length;
        memcpy(maker->best, maker->run, maker->run_length);
    }
    maker->run_length = 0;
}

static void begin_way(key_maker *maker) {
    maker->run_length = 0;
    maker->best_length = 0;
    maker->plain = true;
    maker->edged = true;
    maker->runs = 0;
    maker->cut = false;
}

static bool end_way(key_maker *maker) {
    shfind_pattern *pattern = maker->pattern;
    end_run(maker);
    if (maker->best_length == 0 || pattern->key_count == SHFIND_KEYS) return false;
    shfind_key *key = &pattern->keys[pattern->key_count];
    memcpy(key->text, maker->best, maker->best_length);
    key->length = maker->best_length;
    shfind_choose_probes(key);
    pattern->key_count++;
    pattern->certain = pattern->certain && maker->plain && !maker->cut;
    pattern->edged = pattern->edged && maker->edged && !maker->cut && maker->runs == 1;
    begin_way(maker);
    return true;
}

static void take_plain(key_maker *maker, core_str_t text) {
    if (maker->depth != 0) return;
    if (text.len > sizeof maker->run - maker->run_length) {
        maker->cut = true;
        end_run(maker);
        return;
    }
    memcpy(maker->run + maker->run_length, text.ptr, text.len);
    maker->run_length += text.len;
}

static void drop_sign(key_maker *maker) {
    while (maker->run_length != 0 && shfind_is_rest((core_str_t){maker->run, maker->run_length}, maker->run_length - 1u)) maker->run_length--;
    if (maker->run_length != 0) maker->run_length--;
}

static bool take_sign(key_maker *maker, shfind_sign sign) {
    if (sign.kind == SHFIND_SIGN_PLAIN) {
        take_plain(maker, sign.text);
        return true;
    }
    if (sign.kind == SHFIND_SIGN_BAR && maker->depth == 0) return end_way(maker);
    if (sign.kind == SHFIND_SIGN_REPEAT) drop_sign(maker);
    end_run(maker);
    maker->plain = false;
    maker->edged = maker->edged && sign.kind == SHFIND_SIGN_EDGE;
    if (sign.kind == SHFIND_SIGN_OPEN) maker->depth++;
    if (sign.kind == SHFIND_SIGN_CLOSE) maker->depth--;
    return true;
}

static bool take_ways(shfind_run *run, key_maker *maker) {
    core_str_t text = {run->pattern.text, run->pattern.length};
    bool fixed = shfind_has(run, SHFIND_FIXED);
    size_t place = 0;
    while (place < text.len) {
        shfind_sign sign = {.kind = SHFIND_SIGN_BAR};
        if (!fixed) {
            sign = shfind_next_sign(text, shfind_has(run, SHFIND_EXTENDED), &place);
        } else {
            place++;
            if (text.ptr[place - 1u] != '\n') sign = (shfind_sign){.text = shfind_part(text, place - 1u, place)};
        }
        if (!take_sign(maker, sign)) return false;
    }
    return end_way(maker);
}

void shfind_make_keys(shfind_run *run) {
    key_maker maker = {.pattern = &run->pattern};
    run->pattern.key_count = 0;
    run->pattern.edged = true;
    run->pattern.certain = !shfind_has(run, SHFIND_WORD | SHFIND_LINE);
    begin_way(&maker);
    if (take_ways(run, &maker)) return;
    run->pattern.key_count = 0;
    run->pattern.certain = false;
    run->pattern.edged = false;
}

static key_probe probe_of(char byte, bool fold) {
    uint8_t value = (uint8_t)byte;
    uint8_t mask = fold && shfind_is_letter(value) ? UINT8_MAX - CASE_BIT : UINT8_MAX;
    return (key_probe){mask, value & mask};
}

static bool is_probed(char byte, key_probe probe) {
    return ((uint8_t)byte & probe.mask) == probe.value;
}

static bool block_has(const key_probe probes[2], const char *first, const char *second) {
    uint8_t found = 0;
    for (size_t index = 0; index < BLOCK; index++) {
        int off = ((uint8_t)first[index] & probes[0].mask) ^ probes[0].value;
        off |= ((uint8_t)second[index] & probes[1].mask) ^ probes[1].value;
        found |= off == 0;
    }
    return found != 0;
}

static bool is_here(const shfind_key *key, bool fold, const char *place) {
    for (size_t index = 0; index < key->length; index++) {
        if (!is_probed(place[index], probe_of(key->text[index], fold))) return false;
    }
    return true;
}

bool shfind_scan(const shfind_key *key, bool fold, core_str_t text, size_t *place) {
    key_probe probes[2] = {probe_of(key->text[key->first], fold), probe_of(key->text[key->second], fold)};
    size_t end = key->length > text.len ? 0 : text.len - key->length + 1u;
    size_t index = 0;
    while (index < end) {
        const char *from = text.ptr + index;
        size_t stop = end - index < BLOCK ? end : index + BLOCK;
        if (stop - index == BLOCK && !block_has(probes, from + key->first, from + key->second)) index = stop;
        for (; index < stop; index++) {
            if (!is_probed(text.ptr[index + key->first], probes[0]) || !is_here(key, fold, text.ptr + index)) continue;
            *place = index;
            return true;
        }
    }
    return false;
}

static uint8_t lines_in_block(const char *text, size_t length) {
    uint8_t count = 0;
    for (size_t index = 0; index < length; index++) count += text[index] == '\n';
    return count;
}

uint64_t shfind_count_lines(core_str_t text) {
    uint64_t count = 0;
    size_t place = 0;
    for (; text.len - place >= COUNT_BLOCK; place += COUNT_BLOCK) count += lines_in_block(text.ptr + place, COUNT_BLOCK);
    return place == text.len ? count : count + lines_in_block(text.ptr + place, text.len - place);
}

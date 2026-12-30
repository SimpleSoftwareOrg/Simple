#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/attemptfile/src/attemptfile_rules.h"

enum { ATTEMPTFILE_CLUSTER = 0, ATTEMPTFILE_EPOCH = 1, ATTEMPTFILE_SEQ = 2, ATTEMPTFILE_PARTS = 3 };

static const char *const attemptfile_marks[ATTEMPTFILE_PARTS + 1] = {"c", "-e", "-a", "."};
static const uint64_t attemptfile_most[ATTEMPTFILE_PARTS] = {UINT32_MAX, UINT32_MAX, UINT64_MAX};
static const char *const attemptfile_endings[] = {"", "spec", "started", "end"};

bool attemptfile_name_write(char name[ATTEMPTFILE_NAME_BYTES], const attemptfile_key *key, attemptfile_kind kind) {
    const uint64_t parts[ATTEMPTFILE_PARTS] = {key->cluster, key->epoch, key->seq};
    core_buf_t into;
    if (!attemptfile_key_valid(key) || kind < ATTEMPTFILE_SPEC || kind > ATTEMPTFILE_END) {
        return false;
    }
    if (!core_buf_init(&into, name, ATTEMPTFILE_NAME_BYTES)) {
        return false;
    }
    for (uint32_t part = 0; part < ATTEMPTFILE_PARTS; part++) {
        core_buf_put_str(&into, core_str_from_cstr(attemptfile_marks[part]));
        core_buf_put_u64(&into, parts[part]);
    }
    core_buf_put_str(&into, core_str_from_cstr(attemptfile_marks[ATTEMPTFILE_PARTS]));
    core_buf_put_str(&into, core_str_from_cstr(attemptfile_endings[kind]));
    return !core_buf_overflow(&into);
}

static bool attemptfile_take_parts(core_str_t *rest, uint64_t parts[ATTEMPTFILE_PARTS]) {
    for (uint32_t part = 0; part < ATTEMPTFILE_PARTS; part++) {
        core_str_t digits;
        if (!core_str_split_once(*rest, core_str_from_cstr(attemptfile_marks[part + 1u]), &digits, rest)) {
            return false;
        }
        if (!core_parse_u64(digits, &parts[part]) || digits.ptr[0] == '0' || parts[part] > attemptfile_most[part]) {
            return false;
        }
    }
    return true;
}

static bool attemptfile_set_key(const uint64_t parts[ATTEMPTFILE_PARTS], attemptfile_key *key) {
    uint32_t cluster = 0;
    uint32_t epoch = 0;
    if (!core_narrow_u32(parts[ATTEMPTFILE_CLUSTER], &cluster) || !core_narrow_u32(parts[ATTEMPTFILE_EPOCH], &epoch)) return false;
    *key = (attemptfile_key){parts[ATTEMPTFILE_SEQ], cluster, epoch};
    return true;
}

bool attemptfile_name_read(core_str_t name, attemptfile_key *key, attemptfile_kind *kind) {
    uint64_t parts[ATTEMPTFILE_PARTS] = {0};
    core_str_t rest;
    core_str_t before;
    if (!core_str_split_once(name, core_str_from_cstr(attemptfile_marks[0]), &before, &rest) || before.len != 0u
        || !attemptfile_take_parts(&rest, parts)) {
        return false;
    }
    for (attemptfile_kind ending = ATTEMPTFILE_SPEC; ending <= ATTEMPTFILE_END; ending++) {
        if (core_str_eq(rest, core_str_from_cstr(attemptfile_endings[ending]))) {
            if (!attemptfile_set_key(parts, key)) return false;
            *kind = ending;
            return true;
        }
    }
    return false;
}

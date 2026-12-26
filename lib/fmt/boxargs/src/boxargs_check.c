#include "lib/fmt/boxargs/src/boxargs_check.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static const char boxargs_root[] = "/";
static const char boxargs_processes[] = "/proc";

static bool boxargs_is_part(core_str_t part) {
    return part.len > 0u && !core_str_eq(part, core_str_from_cstr(".")) && !core_str_eq(part, core_str_from_cstr(".."));
}

static bool boxargs_is_path(const char *path) {
    core_str_t slash = core_str_from_cstr(boxargs_root);
    core_str_t part;
    core_str_t rest;
    bool more = true;
    if (!core_str_split_once(core_str_from_cstr(path), slash, &part, &rest) || part.len > 0u) {
        return false;
    }
    if (rest.len == 0u) {
        return true;
    }
    while (more) {
        more = core_str_split_once(rest, slash, &part, &rest);
        if (!boxargs_is_part(part)) {
            return false;
        }
    }
    return true;
}

static bool boxargs_within(const char *path, const char *outer) {
    size_t len = strlen(outer);
    return strncmp(path, outer, len) == 0 && (path[len] == '\0' || path[len] == '/');
}

static boxargs_refusal boxargs_path_check(const char *path) {
    if (!boxargs_is_path(path)) {
        return BOXARGS_NO_PATH;
    }
    return strcmp(path, boxargs_root) == 0 || boxargs_within(path, boxargs_processes) ? BOXARGS_RESERVED_PATH : BOXARGS_FINE;
}

static boxargs_refusal boxargs_source_check(const boxargs_mount *mount) {
    if (mount->access != BOXARGS_MEMORY) {
        return mount->size == 0u ? boxargs_path_check(mount->from) : BOXARGS_SIZE_AND_ACCESS_DIFFER;
    }
    return mount->from == NULL && mount->size > 0u && mount->size <= INT64_MAX ? BOXARGS_FINE : BOXARGS_SIZE_AND_ACCESS_DIFFER;
}

static boxargs_refusal boxargs_mount_check(const boxargs_mount *mount) {
    boxargs_refusal refusal;
    if (mount->access < BOXARGS_READ_ONLY || mount->access > BOXARGS_MEMORY) {
        return BOXARGS_NO_ACCESS;
    }
    refusal = boxargs_source_check(mount);
    return refusal == BOXARGS_FINE ? boxargs_path_check(mount->to) : refusal;
}

static bool boxargs_is_name(const char *name) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789";
    static const char digits[] = "0123456789";
    return name != NULL && name[0] != '\0' && strspn(name, digits) == 0u && name[strspn(name, letters)] == '\0';
}

static bool boxargs_limited(const boxargs_limits *limits) {
    return limits->cpu_ms > 0u && limits->wall_ms > 0u && limits->memory_bytes > 0u && limits->processes > 0u && limits->open_files > 0u;
}

static boxargs_refusal boxargs_fields_check(const boxargs *box) {
    for (uint32_t place = 0; place < box->mount_count; place++) {
        boxargs_refusal refusal = boxargs_mount_check(&box->mounts[place]);
        if (refusal != BOXARGS_FINE) {
            return refusal;
        }
    }
    for (uint32_t place = 0; place < box->pair_count; place++) {
        if (!boxargs_is_name(box->pairs[place].name) || box->pairs[place].value == NULL) {
            return BOXARGS_NO_NAME;
        }
    }
    return BOXARGS_FINE;
}

static size_t boxargs_letters(const boxargs *box) {
    size_t letters = strlen(box->work);
    for (uint32_t place = 0; place < box->mount_count; place++) {
        letters += core_str_from_cstr(box->mounts[place].from).len + strlen(box->mounts[place].to);
    }
    for (uint32_t place = 0; place < box->pair_count; place++) {
        letters += strlen(box->pairs[place].name) + strlen(box->pairs[place].value);
    }
    return letters;
}

static void boxargs_sort(uint32_t *order, const char *const *keys, uint32_t count) {
    for (uint32_t next = 0; next < count; next++) {
        uint32_t place = next;
        while (place > 0u && strcmp(keys[next], keys[order[place - 1u]]) < 0) {
            order[place] = order[place - 1u];
            place--;
        }
        order[place] = next;
    }
}

static boxargs_refusal boxargs_pairs_order(const boxargs *box, uint32_t *order) {
    const char *keys[BOXARGS_PAIRS];
    for (uint32_t place = 0; place < box->pair_count; place++) {
        keys[place] = box->pairs[place].name;
    }
    boxargs_sort(order, keys, box->pair_count);
    for (uint32_t place = 1; place < box->pair_count; place++) {
        if (strcmp(keys[order[place - 1u]], keys[order[place]]) == 0) {
            return BOXARGS_NAME_TWICE;
        }
    }
    return BOXARGS_FINE;
}

static boxargs_refusal boxargs_nesting_check(const boxargs_mount *outer, const boxargs_mount *inner) {
    if (!boxargs_within(inner->to, outer->to)) {
        return BOXARGS_FINE;
    }
    if (strcmp(inner->to, outer->to) == 0) {
        return BOXARGS_PLACE_TWICE;
    }
    return inner->access == BOXARGS_READ_ONLY && outer->access != BOXARGS_READ_ONLY ? BOXARGS_READ_ONLY_INSIDE_WRITABLE : BOXARGS_FINE;
}

static boxargs_refusal boxargs_mounts_order(const boxargs *box, uint32_t *order) {
    const char *keys[BOXARGS_MOUNTS];
    for (uint32_t place = 0; place < box->mount_count; place++) {
        keys[place] = box->mounts[place].to;
    }
    boxargs_sort(order, keys, box->mount_count);
    for (uint32_t inner = 1; inner < box->mount_count; inner++) {
        for (uint32_t outer = 0; outer < inner; outer++) {
            boxargs_refusal refusal = boxargs_nesting_check(&box->mounts[order[outer]], &box->mounts[order[inner]]);
            if (refusal != BOXARGS_FINE) {
                return refusal;
            }
        }
    }
    return BOXARGS_FINE;
}

boxargs_refusal boxargs_check(const boxargs *box, boxargs_order *order) {
    boxargs_refusal refusal;
    if (box->mount_count > BOXARGS_MOUNTS || box->pair_count > BOXARGS_PAIRS) {
        return BOXARGS_TOO_MANY;
    }
    if (!boxargs_limited(&box->limits)) {
        return BOXARGS_NO_LIMIT;
    }
    if (!boxargs_is_path(box->work)) {
        return BOXARGS_NO_PATH;
    }
    refusal = boxargs_fields_check(box);
    if (refusal == BOXARGS_FINE && boxargs_letters(box) > BOXARGS_LETTERS) {
        refusal = BOXARGS_TOO_LONG;
    }
    refusal = refusal == BOXARGS_FINE ? boxargs_mounts_order(box, order->mounts) : refusal;
    return refusal == BOXARGS_FINE ? boxargs_pairs_order(box, order->pairs) : refusal;
}

#include "lib/fmt/kernkeys/kernkeys.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"

enum { KERNKEYS_SHORTEST_FIELD = sizeof " 0" - 1 };

static bool kernkeys_whole(core_str_t text) {
    return text.ptr != NULL && text.len > 0u && text.ptr[text.len - 1u] == '\n';
}

static core_str_t kernkeys_after(core_str_t text, size_t count) {
    return (core_str_t){text.ptr + count, text.len - count};
}

static bool kernkeys_next_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0u) {
        return false;
    }
    core_str_halve(*rest, core_str_from_cstr("\n"), line, rest);
    return true;
}

static bool kernkeys_only_line(core_str_t text, core_str_t *line) {
    core_str_t rest = text;
    return kernkeys_whole(text) && kernkeys_next_line(&rest, line) && rest.len == 0u;
}

static size_t kernkeys_name_length(core_str_t line) {
    size_t length = 0;
    while (length < line.len && line.ptr[length] != ' ' && line.ptr[length] != ':') {
        length++;
    }
    return length;
}

static bool kernkeys_named_line(core_str_t text, core_str_t name, core_str_t *after) {
    core_str_t rest = text;
    core_str_t line;
    if (!kernkeys_whole(text) || name.len == 0u) {
        return false;
    }
    while (kernkeys_next_line(&rest, &line)) {
        size_t length = kernkeys_name_length(line);
        if (core_str_eq((core_str_t){line.ptr, length}, name)) {
            *after = kernkeys_after(line, length);
            return true;
        }
    }
    return false;
}

static core_str_t kernkeys_without_unit(core_str_t field) {
    core_str_t number;
    core_str_t behind;
    bool has_unit = core_str_split_once(field, core_str_from_cstr(" kB"), &number, &behind);
    return has_unit && behind.len == 0u ? number : field;
}

bool kernkeys_find(core_str_t text, core_str_t key, uint64_t *value) {
    core_str_t field;
    if (!kernkeys_named_line(text, key, &field) || field.len < KERNKEYS_SHORTEST_FIELD) {
        return false;
    }
    if (field.ptr[0] == ' ') {
        return core_parse_u64(kernkeys_after(field, 1u), value);
    }
    field = kernkeys_after(field, 1u);
    if (field.ptr[0] != ' ') {
        return false;
    }
    while (field.len > 0u && field.ptr[0] == ' ') {
        field = kernkeys_after(field, 1u);
    }
    return core_parse_u64(kernkeys_without_unit(field), value);
}

bool kernkeys_pressure(core_str_t text, core_str_t kind, uint64_t *total_us) {
    core_str_t fields;
    core_str_t number;
    if (!kernkeys_named_line(text, kind, &fields) || !core_str_starts_with(fields, core_str_from_cstr(" avg10="))) {
        return false;
    }
    return core_str_split_once(fields, core_str_from_cstr(" total="), NULL, &number) && core_parse_u64(number, total_us);
}

bool kernkeys_limit(core_str_t text, kernlimit *limit) {
    kernlimit parsed = {0};
    core_str_t line;
    core_str_t amount;
    core_str_t period;
    if (limit == NULL || !kernkeys_only_line(text, &line)) {
        return false;
    }
    if (core_str_split_once(line, core_str_from_cstr(" "), &amount, &period)) {
        if (!core_parse_u64(period, &parsed.period_us) || parsed.period_us == 0u) {
            return false;
        }
    }
    parsed.none = core_str_eq(amount, core_str_from_cstr("max"));
    if (!parsed.none && !core_parse_u64(amount, &parsed.amount)) {
        return false;
    }
    *limit = parsed;
    return true;
}

static bool kernkeys_cpu_range(core_str_t part, uint64_t *first, uint64_t *last) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(part, core_str_from_cstr("-"), &head, &tail)) {
        tail = head;
    }
    return core_parse_u64(head, first) && core_parse_u64(tail, last) && *first <= *last && *last < KERNKEYS_CPUS_MAX;
}

static void kernkeys_cpu_add(kerncpus *set, uint64_t first, uint64_t last) {
    for (uint64_t cpu = first; cpu <= last; cpu++) {
        set->word[cpu / KERNKEYS_CPUS_OF_WORD] |= UINT64_C(1) << (cpu % KERNKEYS_CPUS_OF_WORD);
        set->count++;
    }
}

static bool kernkeys_cpu_list(core_str_t rest, kerncpus *set) {
    uint64_t next = 0;
    bool more = true;
    while (more) {
        core_str_t part;
        uint64_t first = 0;
        uint64_t last = 0;
        more = core_str_split_once(rest, core_str_from_cstr(","), &part, &rest);
        if (!kernkeys_cpu_range(part, &first, &last) || first < next) {
            return false;
        }
        kernkeys_cpu_add(set, first, last);
        next = last + 1u;
    }
    return true;
}

bool kernkeys_cpus(core_str_t text, kerncpus *set) {
    kerncpus parsed = {0};
    core_str_t line;
    if (set == NULL || !kernkeys_only_line(text, &line) || !kernkeys_cpu_list(line, &parsed)) {
        return false;
    }
    *set = parsed;
    return true;
}

bool kernkeys_own_group(core_str_t text, core_str_t *path) {
    core_str_t rest = text;
    core_str_t line;
    if (path == NULL || !kernkeys_whole(text)) {
        return false;
    }
    while (kernkeys_next_line(&rest, &line)) {
        if (core_str_starts_with(line, core_str_from_cstr("0::/"))) {
            *path = kernkeys_after(line, sizeof "0::" - 1u);
            return true;
        }
    }
    return false;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_result_events.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

enum {
    DISK_BASE_TEN = 10u,
    DISK_RUN_DIGITS_MAX = 17u,
    DISK_TIME_LEN = 16u,
    DISK_PERCENT_DIV = 20u,
    DISK_PERCENT_MUL = 19u
};

static const uint64_t DISK_RUN_ID_MAX = (UINT64_C(1) << 56) - 1u;
static const uint64_t DISK_SEVEN_DAYS_US = UINT64_C(604800000000);

static const char *const disk_reason_texts[DISK_REASON_COUNT] = {
    "No rule matches.",
    "The name is not a valid run number.",
    "The run is no longer in the ledger.",
    "The entry is older than the run of this number.",
    "The run is still at work.",
    "The run was discarded.",
    "The pull request is merged.",
    "The pull request is not merged.",
    "The run is ready and waiting to go out.",
    "The run failed, so a person decides.",
    "The factory needs this entry.",
    "A copy set aside seven days ago or more.",
    "A copy set aside less than seven days ago.",
    "The current copy was not read whole.",
    "A run is currently preparing.",
    "Most of the size can be rebuilt.",
    "The entry was not read to the end.",
    "The entry changed since the last reading."
};

static const char *const disk_kept_work_names[] = {
    "mirror", "gate-mirror", "hooks", "gh", "runs", "cache", "briefs", "publish"
};

static bool disk_parse_run_id(core_str_t name, uint64_t *run_out) {
    uint64_t value = 0u;
    if (name.len == 0u || name.len > DISK_RUN_DIGITS_MAX || name.ptr[0] == '0') {
        return false;
    }
    for (size_t index = 0u; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        uint64_t digit;
        if (byte < '0' || byte > '9') {
            return false;
        }
        digit = (uint64_t)(byte - '0');
        if (value > (DISK_RUN_ID_MAX - digit) / DISK_BASE_TEN) {
            return false;
        }
        value = value * DISK_BASE_TEN + digit;
    }
    *run_out = value;
    return value >= 1u;
}

static bool disk_parse_digits(core_str_t text, size_t start, size_t count, uint32_t *val_out) {
    uint32_t value = 0u;
    for (size_t index = 0u; index < count; index++) {
        unsigned char byte = (unsigned char)text.ptr[start + index];
        if (byte < '0' || byte > '9') {
            return false;
        }
        value = value * DISK_BASE_TEN + (uint32_t)(byte - '0');
    }
    *val_out = value;
    return true;
}

static bool disk_parse_date(core_str_t time_part) {
    uint32_t year = 0u;
    uint32_t month = 0u;
    uint32_t day = 0u;
    if (!disk_parse_digits(time_part, 0u, 4u, &year)) {
        return false;
    }
    if (!disk_parse_digits(time_part, 4u, 2u, &month) || month < 1u || month > 12u) {
        return false;
    }
    if (!disk_parse_digits(time_part, 6u, 2u, &day) || day < 1u || day > 31u) {
        return false;
    }
    return true;
}

static bool disk_parse_clock(core_str_t time_part) {
    uint32_t hour = 0u;
    uint32_t minute = 0u;
    uint32_t second = 0u;
    if (!disk_parse_digits(time_part, 9u, 2u, &hour) || hour > 23u) {
        return false;
    }
    if (!disk_parse_digits(time_part, 11u, 2u, &minute) || minute > 59u) {
        return false;
    }
    if (!disk_parse_digits(time_part, 13u, 2u, &second) || second > 59u) {
        return false;
    }
    return true;
}

static bool disk_parse_aside(core_str_t name) {
    core_str_t first = core_str_from_cstr("mirror.aside-");
    core_str_t second = core_str_from_cstr("gate-mirror.aside-");
    size_t offset = 0u;
    core_str_t time_part;
    if (core_str_starts_with(name, first)) {
        offset = first.len;
    } else if (core_str_starts_with(name, second)) {
        offset = second.len;
    } else {
        return false;
    }
    time_part = (core_str_t){.ptr = name.ptr + offset, .len = name.len - offset};
    if (time_part.len != DISK_TIME_LEN || time_part.ptr[8u] != 'T' || time_part.ptr[15u] != 'Z') {
        return false;
    }
    return disk_parse_date(time_part) && disk_parse_clock(time_part);
}

static bool disk_is_kept_work(core_str_t name) {
    size_t count = sizeof disk_kept_work_names / sizeof disk_kept_work_names[0];
    for (size_t index = 0u; index < count; index++) {
        if (core_str_eq(name, core_str_from_cstr(disk_kept_work_names[index]))) {
            return true;
        }
    }
    return false;
}

static bool disk_is_aged(int64_t newest_us, int64_t now_us) {
    uint64_t age_us;
    if (now_us < newest_us) {
        return false;
    }
    age_us = (uint64_t)now_us - (uint64_t)newest_us;
    return age_us >= DISK_SEVEN_DAYS_US;
}

static bool disk_is_rebuildable(uint64_t bytes, uint64_t rebuild_bytes) {
    uint64_t quot;
    uint64_t rem;
    uint64_t num;
    uint64_t need;
    if (bytes == 0u) {
        return false;
    }
    quot = bytes / DISK_PERCENT_DIV;
    rem = bytes % DISK_PERCENT_DIV;
    num = rem * DISK_PERCENT_MUL;
    need = quot * DISK_PERCENT_MUL + num / DISK_PERCENT_DIV + (num % DISK_PERCENT_DIV != 0u ? 1u : 0u);
    return rebuild_bytes >= need;
}

static disk_verdict disk_guard_verdict(disk_verdict got, const disk_facts *facts) {
    if (got.label != DISK_LABEL_GARBAGE) {
        return got;
    }
    if (!facts->whole) {
        got.label = DISK_LABEL_UNKNOWN;
        got.reason = DISK_REASON_NOT_WHOLE;
    } else if (facts->changed) {
        got.label = DISK_LABEL_UNKNOWN;
        got.reason = DISK_REASON_CHANGED;
    }
    return got;
}

static disk_verdict disk_say(uint64_t run_id, uint8_t label, uint8_t reason) {
    return (disk_verdict){.run_id = run_id, .label = label, .reason = reason};
}

static disk_verdict disk_judge_stage(const disk_run *run) {
    switch (run->stage) {
    case DISK_STAGE_AT_WORK:
        return disk_say(run->run_id, DISK_LABEL_KEEP, DISK_REASON_AT_WORK);
    case DISK_STAGE_DISCARDED:
        return disk_say(run->run_id, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED);
    case DISK_STAGE_PUBLISHED:
        if (run->pull != 0u && run->pull_state == RUN_PULL_MERGED) {
            return disk_say(run->run_id, DISK_LABEL_GARBAGE, DISK_REASON_PULL_MERGED);
        }
        return disk_say(run->run_id, DISK_LABEL_KEEP, DISK_REASON_PULL_NOT_MERGED);
    case DISK_STAGE_READY:
        return disk_say(run->run_id, DISK_LABEL_KEEP, DISK_REASON_NOT_PUBLISHED);
    default:
        return disk_say(run->run_id, DISK_LABEL_UNKNOWN, DISK_REASON_FAILED);
    }
}

static disk_verdict disk_judge_run(const disk_facts *facts, const disk_run *run) {
    uint64_t run_id = disk_rules_run(facts);
    if (run_id == 0u) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NOT_RUN_NUMBER);
    }
    if (run == NULL || run->run_id != run_id || run->stage == DISK_STAGE_NONE) {
        return disk_say(run_id, DISK_LABEL_UNKNOWN, DISK_REASON_NO_LEDGER_ROW);
    }
    if (facts->newest_us < run->asked_us) {
        return disk_say(run_id, DISK_LABEL_UNKNOWN, DISK_REASON_OLDER_THAN_RUN);
    }
    return disk_judge_stage(run);
}

static disk_verdict disk_judge_aside(const disk_facts *facts) {
    if (!disk_is_aged(facts->newest_us, facts->now_us)) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_TOO_NEW);
    }
    if (!facts->mirror_whole) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE);
    }
    if (facts->run_preparing) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_RUN_PREPARING);
    }
    return disk_say(0u, DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE);
}

static disk_verdict disk_judge_other(const disk_facts *facts) {
    if (disk_is_rebuildable(facts->bytes, facts->rebuild_bytes)) {
        return disk_say(0u, DISK_LABEL_REBUILD, DISK_REASON_REBUILDABLE);
    }
    return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
}

static disk_verdict disk_judge_work(const disk_facts *facts) {
    if (disk_is_kept_work(facts->name)) {
        return disk_say(0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS);
    }
    if (disk_parse_aside(facts->name)) {
        return disk_judge_aside(facts);
    }
    return disk_judge_other(facts);
}

static bool disk_facts_ok(const disk_facts *facts) {
    return facts != NULL && (facts->name.ptr != NULL || facts->name.len == 0u);
}

uint64_t disk_rules_run(const disk_facts *facts) {
    uint64_t run_id = 0u;
    if (!disk_facts_ok(facts) || (facts->place != DISK_PLACE_RUNS && facts->place != DISK_PLACE_CACHES)) {
        return 0u;
    }
    return disk_parse_run_id(facts->name, &run_id) ? run_id : 0u;
}

disk_verdict disk_rules_judge(const disk_facts *facts, const disk_run *run) {
    if (!disk_facts_ok(facts)) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
    }
    switch (facts->place) {
    case DISK_PLACE_RUNS:
    case DISK_PLACE_CACHES:
        return disk_guard_verdict(disk_judge_run(facts, run), facts);
    case DISK_PLACE_WORK:
        return disk_guard_verdict(disk_judge_work(facts), facts);
    case DISK_PLACE_OTHER:
        return disk_judge_other(facts);
    default:
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
    }
}

core_str_t disk_rules_words(uint8_t reason) {
    if (reason >= DISK_REASON_COUNT) {
        return core_str_from_cstr("unknown");
    }
    return core_str_from_cstr(disk_reason_texts[reason]);
}

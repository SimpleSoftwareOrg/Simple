#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/factory_work/run/catalog_records/run_result_records.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

enum {
    DISK_RUN_DIGITS_MAX = 17u,
    DISK_RUN_ID_BITS = 56,
    DISK_PERCENT_DIV = 20u,
    DISK_PERCENT_MUL = 19u
};

enum {
    STAMP_MONTH_AT = 4,
    STAMP_DAY_AT = 6,
    STAMP_CLOCK_MARK_AT = 8,
    STAMP_PART_DIGITS = 2,
    STAMP_HOUR_AT = STAMP_CLOCK_MARK_AT + 1,
    STAMP_MINUTE_AT = STAMP_HOUR_AT + STAMP_PART_DIGITS,
    STAMP_SECOND_AT = STAMP_MINUTE_AT + STAMP_PART_DIGITS,
    STAMP_END_MARK_AT = STAMP_SECOND_AT + STAMP_PART_DIGITS,
    STAMP_BYTES
};

static const uint64_t DISK_RUN_ID_MAX = (UINT64_C(1) << DISK_RUN_ID_BITS) - 1u;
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
    "A copy set aside and unchanged for seven days.",
    "A copy set aside or changed in the last seven days.",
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
        if (value > (DISK_RUN_ID_MAX - digit) / CORE_DECIMAL_BASE) {
            return false;
        }
        value = value * CORE_DECIMAL_BASE + digit;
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
        value = value * CORE_DECIMAL_BASE + (uint32_t)(byte - '0');
    }
    *val_out = value;
    return true;
}

static bool disk_parse_date(core_str_t stamp, int32_t *day) {
    char text[EUTIME_DAY_TEXT_BYTES];
    size_t wrote = 0u;
    for (size_t index = 0u; index < STAMP_CLOCK_MARK_AT; index++) {
        if (index == STAMP_MONTH_AT || index == STAMP_DAY_AT) {
            text[wrote] = '-';
            wrote++;
        }
        text[wrote] = stamp.ptr[index];
        wrote++;
    }
    return eutime_day_from_text((core_str_t){.ptr = text, .len = sizeof text}, day);
}

static bool disk_parse_clock(core_str_t stamp, uint32_t *seconds) {
    uint32_t hour = 0u;
    uint32_t minute = 0u;
    uint32_t second = 0u;
    if (!disk_parse_digits(stamp, STAMP_HOUR_AT, STAMP_PART_DIGITS, &hour) || hour >= CORE_HOURS_PER_DAY) {
        return false;
    }
    if (!disk_parse_digits(stamp, STAMP_MINUTE_AT, STAMP_PART_DIGITS, &minute) || minute >= CORE_MINUTES_PER_HOUR) {
        return false;
    }
    if (!disk_parse_digits(stamp, STAMP_SECOND_AT, STAMP_PART_DIGITS, &second) || second >= CORE_SECONDS_PER_MINUTE) {
        return false;
    }
    *seconds = hour * CORE_SECONDS_PER_HOUR + minute * CORE_SECONDS_PER_MINUTE + second;
    return true;
}

static bool disk_parse_moment(core_str_t stamp, int64_t *moment_us) {
    int32_t day = 0;
    uint32_t seconds = 0u;
    if (stamp.len != STAMP_BYTES || stamp.ptr[STAMP_CLOCK_MARK_AT] != 'T' || stamp.ptr[STAMP_END_MARK_AT] != 'Z') {
        return false;
    }
    if (!disk_parse_date(stamp, &day) || !disk_parse_clock(stamp, &seconds)) {
        return false;
    }
    *moment_us = ((int64_t)day * CORE_SECONDS_PER_DAY + (int64_t)seconds) * CORE_MICROS_PER_SECOND;
    return true;
}

static bool disk_parse_aside(core_str_t name, int64_t *aside_us) {
    static const char *const heads[] = {"mirror.aside-", "gate-mirror.aside-"};
    for (size_t index = 0u; index < sizeof heads / sizeof heads[0]; index++) {
        core_str_t head = core_str_from_cstr(heads[index]);
        if (core_str_starts_with(name, head)) {
            return disk_parse_moment((core_str_t){.ptr = name.ptr + head.len, .len = name.len - head.len}, aside_us);
        }
    }
    return false;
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

static bool disk_is_aged(int64_t since_us, int64_t now_us) {
    uint64_t age_us;
    if (now_us < since_us) {
        return false;
    }
    age_us = (uint64_t)now_us - (uint64_t)since_us;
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

static disk_verdict disk_judge_aside(const disk_facts *facts, int64_t aside_us) {
    int64_t since_us = facts->newest_us > aside_us ? facts->newest_us : aside_us;
    if (!disk_is_aged(since_us, facts->now_us)) {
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
    if (!facts->whole) {
        return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NOT_WHOLE);
    }
    if (disk_is_rebuildable(facts->bytes, facts->rebuild_bytes)) {
        return disk_say(0u, DISK_LABEL_REBUILD, DISK_REASON_REBUILDABLE);
    }
    return disk_say(0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
}

static disk_verdict disk_judge_work(const disk_facts *facts) {
    int64_t aside_us = 0;
    if (disk_is_kept_work(facts->name)) {
        return disk_say(0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS);
    }
    if (disk_parse_aside(facts->name, &aside_us)) {
        return disk_judge_aside(facts, aside_us);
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

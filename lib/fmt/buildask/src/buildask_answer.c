#include <string.h>

#include "lib/fmt/buildask/src/buildask_fields.h"

#define BUILDASK_COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const char *const buildask_verdicts[] = {"green", "red", "not-proven", "machine-fault"};
static const char *const buildask_levels[] = {"rehearsal", "shared-machine", "clean-machine"};
static const char *const buildask_classes[] = {"quick", "judge"};
static const char *const buildask_sayings[] = {"red", "green", "nothing", "did-not-run"};
static const char *const buildask_whys[] = {"always", "trial", "drawn"};

static const buildask_field buildask_answer_fields[] = {
    {"build answer 2\nkey ", offsetof(buildask_answer, key), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"asker ", offsetof(buildask_answer, asker), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"verdict ", offsetof(buildask_answer, verdict), BUILDASK_COUNT(buildask_verdicts), buildask_verdicts, BUILDASK_AS_WORD, false},
    {"level ", offsetof(buildask_answer, level), BUILDASK_COUNT(buildask_levels), buildask_levels, BUILDASK_AS_WORD, false},
    {"class ", offsetof(buildask_answer, engine_class), BUILDASK_COUNT(buildask_classes), buildask_classes, BUILDASK_AS_WORD, false},
    {"engine ", offsetof(buildask_answer, engine), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"machine ", offsetof(buildask_answer, machine), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"required ", offsetof(buildask_answer, required), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"covered ", offsetof(buildask_answer, covered), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"ran ", offsetof(buildask_answer, ran), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"stored ", offsetof(buildask_answer, stored), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"not covered ", offsetof(buildask_answer, not_covered), BUILDASK_GAPS_BYTES, NULL, BUILDASK_AS_TEXT, false},
    {"waited ", offsetof(buildask_answer, waited_ms), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"first red ", offsetof(buildask_answer, first_red_ms), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"ended ", offsetof(buildask_answer, ended_ms), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"peak ", offsetof(buildask_answer, peak_bytes), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"log ", offsetof(buildask_answer, log), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"reds ", offsetof(buildask_answer, red), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"touched ", offsetof(buildask_answer, touched), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"checks ", offsetof(buildask_answer, check_count), 0, NULL, BUILDASK_AS_NUMBER, false},
};
static const buildask_field buildask_red_fields[] = {
    {"red ", offsetof(buildask_red, machine), 0, NULL, BUILDASK_AS_NUMBER, true},
    {"", offsetof(buildask_red, name), BUILDASK_NAME_BYTES, NULL, BUILDASK_AS_NAME, false},
    {"says ", offsetof(buildask_red, text), BUILDASK_TEXT_BYTES, NULL, BUILDASK_AS_TEXT, false},
};
static const buildask_field buildask_touched_fields[] = {
    {"file ", 0, BUILDASK_NAME_BYTES, NULL, BUILDASK_AS_NAME, false},
};
static const buildask_field buildask_check_fields[] = {
    {"check ", offsetof(buildask_check_row, said), BUILDASK_COUNT(buildask_sayings), buildask_sayings, BUILDASK_AS_WORD, true},
    {"", offsetof(buildask_check_row, why), BUILDASK_COUNT(buildask_whys), buildask_whys, BUILDASK_AS_WORD, true},
    {"", offsetof(buildask_check_row, drawn), 0, NULL, BUILDASK_AS_NUMBER, true},
    {"", offsetof(buildask_check_row, milliseconds), 0, NULL, BUILDASK_AS_NUMBER, true},
    {"", offsetof(buildask_check_row, version), 0, NULL, BUILDASK_AS_DIGEST, true},
    {"", offsetof(buildask_check_row, name), BUILDASK_NAME_BYTES, NULL, BUILDASK_AS_NAME, false},
};

typedef struct buildask_rows {
    buildask_line line;
    size_t offset;
    size_t stride;
    uint64_t count;
} buildask_rows;

enum { BUILDASK_ROW_REDS, BUILDASK_ROW_TOUCHED, BUILDASK_ROW_CHECKS, BUILDASK_ROW_KINDS };

static const buildask_line buildask_answer_line = {buildask_answer_fields, BUILDASK_COUNT(buildask_answer_fields)};

static uint64_t buildask_least(uint64_t count, uint64_t most) {
    return count < most ? count : most;
}

static void buildask_rows_of(const buildask_answer *answer, buildask_rows rows[BUILDASK_ROW_KINDS]) {
    rows[BUILDASK_ROW_REDS] = (buildask_rows){{buildask_red_fields, BUILDASK_COUNT(buildask_red_fields)}, offsetof(buildask_answer, reds),
                              sizeof answer->reds[0], buildask_least(answer->red, BUILDASK_REDS)};
    rows[BUILDASK_ROW_TOUCHED] = (buildask_rows){{buildask_touched_fields, BUILDASK_COUNT(buildask_touched_fields)}, offsetof(buildask_answer, touched_names),
                              sizeof answer->touched_names[0], buildask_least(answer->touched, BUILDASK_TOUCHED)};
    rows[BUILDASK_ROW_CHECKS] = (buildask_rows){{buildask_check_fields, BUILDASK_COUNT(buildask_check_fields)}, offsetof(buildask_answer, checks),
                              sizeof answer->checks[0], buildask_least(answer->check_count, BUILDASK_CHECKS)};
}

static bool buildask_answer_valid(const buildask_answer *answer) {
    return buildask_digest_set(&answer->key) && buildask_digest_set(&answer->engine) && answer->check_count <= BUILDASK_CHECKS;
}

static bool buildask_machines_valid(const buildask_answer *answer) {
    for (uint64_t row = 0; row < buildask_least(answer->red, BUILDASK_REDS); row++) {
        uint64_t machine = answer->reds[row].machine;
        if (machine > BUILDASK_MACHINES || (answer->machine != 0u && machine != answer->machine)) {
            return false;
        }
    }
    return answer->machine <= BUILDASK_MACHINES;
}

static bool buildask_answer_put(core_buf_t *into, const buildask_answer *answer) {
    buildask_rows rows[BUILDASK_ROW_KINDS];
    buildask_rows_of(answer, rows);
    if (!buildask_answer_valid(answer) || !buildask_machines_valid(answer) || !buildask_put(into, answer, buildask_answer_line)) {
        return false;
    }
    for (size_t kind = 0; kind < BUILDASK_ROW_KINDS; kind++) {
        for (uint64_t row = 0; row < rows[kind].count; row++) {
            if (!buildask_put(into, (const char *)answer + rows[kind].offset + row * rows[kind].stride, rows[kind].line)) {
                return false;
            }
        }
    }
    return true;
}

static bool buildask_answer_take(core_str_t rest, buildask_answer *answer) {
    buildask_rows rows[BUILDASK_ROW_KINDS];
    if (!buildask_take(&rest, answer, buildask_answer_line) || !buildask_answer_valid(answer)) {
        return false;
    }
    buildask_rows_of(answer, rows);
    for (size_t kind = 0; kind < BUILDASK_ROW_KINDS; kind++) {
        for (uint64_t row = 0; row < rows[kind].count; row++) {
            if (!buildask_take(&rest, (char *)answer + rows[kind].offset + row * rows[kind].stride, rows[kind].line)) {
                return false;
            }
        }
    }
    return rest.len == 0u && buildask_machines_valid(answer);
}

bool buildask_answer_write(core_buf_t *into, const buildask_answer *answer) {
    size_t before = core_buf_len(into);
    bool written = buildask_answer_put(into, answer);
    if (!written) {
        core_buf_truncate(into, before);
    }
    return written;
}

bool buildask_answer_read(core_str_t text, buildask_answer *answer) {
    bool taken;
    memset(answer, 0, sizeof *answer);
    taken = buildask_answer_take(text, answer);
    if (!taken) {
        memset(answer, 0, sizeof *answer);
    }
    return taken;
}

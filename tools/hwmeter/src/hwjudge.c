#include "tools/hwmeter/hwjudge.h"

#include <stddef.h>
#include <string.h>

enum { HWJUDGE_QUIET_MS = 5000, HWJUDGE_GAP_MS = 100, HWJUDGE_LINES_MAX = 1000, HWJUDGE_MILLE = 1000, HWJUDGE_ALLOWED_MILLE = 50 };

static const int64_t hwjudge_most = INT64_C(1) << 40u;

static const char *const hwjudge_words[] = {", good\n", ", BAD: too far off\n", ", BAD: a second is missing\n", ", BAD: a field is empty\n"};

static const hwline_column hwjudge_columns[HWTRUTH_KINDS] = {
    [HWTRUTH_CPU] = HWLINE_CPU_OURS,
    [HWTRUTH_MEMORY] = HWLINE_MEM_OURS,
    [HWTRUTH_TMPFS] = HWLINE_MEM_OURS,
    [HWTRUTH_CACHE] = HWLINE_MEM_OURS,
    [HWTRUTH_DISK] = HWLINE_WRITE_KIB_OURS,
};

typedef struct hwjudge_mean {
    int64_t weighted;
    int64_t span_ms;
} hwjudge_mean;

typedef struct hwjudge_walk {
    const hwtruth *truth;
    hwline_column column;
    int64_t reached_ms;
    uint32_t lines;
    hwjudge_mean quiet;
    hwjudge_mean busy;
} hwjudge_walk;

static bool hwjudge_next(core_str_t *rest, core_str_t *text) {
    const char *end = rest->len == 0u ? NULL : memchr(rest->ptr, '\n', rest->len);
    if (end == NULL) {
        return false;
    }
    *text = (core_str_t){rest->ptr, (size_t)(end - rest->ptr) + 1u};
    *rest = (core_str_t){end + 1, rest->len - text->len};
    return true;
}

static bool hwjudge_joins(const hwjudge_walk *walk, int64_t begin_ms, int64_t span_ms) {
    int64_t gap = begin_ms - walk->reached_ms;
    bool joined = gap <= HWJUDGE_GAP_MS && (walk->lines == 0u || gap >= -HWJUDGE_GAP_MS);
    return joined && span_ms > 0 && span_ms <= HWJUDGE_QUIET_MS && walk->lines < HWJUDGE_LINES_MAX;
}

static hwjudge_verdict hwjudge_add(hwjudge_mean *mean, int64_t value, int64_t span_ms) {
    if (value < 0 || value > hwjudge_most) {
        return HWJUDGE_EMPTY;
    }
    mean->weighted += value * span_ms;
    mean->span_ms += span_ms;
    return HWJUDGE_GOOD;
}

static hwjudge_verdict hwjudge_line(hwjudge_walk *walk, const hwline *line) {
    int64_t begin_ms = line->at_ms - line->span_ms;
    if (line->at_ms <= walk->truth->number[HWTRUTH_START_MS] - HWJUDGE_QUIET_MS || begin_ms >= walk->truth->number[HWTRUTH_END_MS]) {
        return HWJUDGE_GOOD;
    }
    if (!hwjudge_joins(walk, begin_ms, line->span_ms)) {
        return HWJUDGE_MISSING;
    }
    walk->reached_ms = line->at_ms;
    walk->lines++;
    if (line->at_ms <= walk->truth->number[HWTRUTH_START_MS]) {
        return hwjudge_add(&walk->quiet, line->value[walk->column], line->span_ms);
    }
    if (begin_ms >= walk->truth->number[HWTRUTH_FULL_MS] && line->at_ms <= walk->truth->number[HWTRUTH_END_MS]) {
        return hwjudge_add(&walk->busy, line->value[walk->column], line->span_ms);
    }
    return HWJUDGE_GOOD;
}

static hwjudge_verdict hwjudge_lines(hwjudge_walk *walk, core_str_t rest, hwline *line) {
    core_str_t text;
    while (hwjudge_next(&rest, &text)) {
        if (hwline_read(text, line) && line->fold == HWLINE_FOLD_ONE) {
            hwjudge_verdict verdict = hwjudge_line(walk, line);
            if (verdict != HWJUDGE_GOOD) {
                return verdict;
            }
        }
    }
    if (walk->reached_ms < walk->truth->number[HWTRUTH_END_MS] - HWJUDGE_GAP_MS || walk->quiet.span_ms == 0 || walk->busy.span_ms == 0) {
        return HWJUDGE_MISSING;
    }
    return HWJUDGE_GOOD;
}

hwjudge_result hwjudge_step(core_str_t lines, const hwtruth *truth, hwline *line) {
    hwjudge_walk walk = {
        .truth = truth,
        .column = hwjudge_columns[truth->kind],
        .reached_ms = truth->number[HWTRUTH_START_MS] - HWJUDGE_QUIET_MS,
    };
    hwjudge_result result = {.verdict = hwjudge_lines(&walk, lines, line)};
    int64_t off;
    if (result.verdict != HWJUDGE_GOOD) {
        return result;
    }
    result.moved = walk.busy.weighted / walk.busy.span_ms - walk.quiet.weighted / walk.quiet.span_ms;
    off = result.moved - (truth->kind == HWTRUTH_CACHE ? 0 : truth->number[HWTRUTH_AMOUNT]);
    off = off < 0 ? -off : off;
    result.off_mille = off * HWJUDGE_MILLE / truth->number[HWTRUTH_AMOUNT];
    result.verdict = off * HWJUDGE_MILLE > truth->number[HWTRUTH_AMOUNT] * HWJUDGE_ALLOWED_MILLE ? HWJUDGE_OFF : HWJUDGE_GOOD;
    return result;
}

static void hwjudge_put(core_buf_t *rows, const char *before, int64_t number) {
    core_buf_put_str(rows, core_str_from_cstr(before));
    core_buf_put_str(rows, core_str_from_cstr(number < 0 ? "-" : ""));
    core_buf_put_u64(rows, (uint64_t)(number < 0 ? -number : number));
}

static void hwjudge_row(core_buf_t *rows, const hwtruth *truth, const hwjudge_result *result) {
    core_buf_put_str(rows, core_str_from_cstr(hwtruth_name(truth->kind)));
    hwjudge_put(rows, ": did ", truth->number[HWTRUTH_AMOUNT]);
    if (result->verdict == HWJUDGE_GOOD || result->verdict == HWJUDGE_OFF) {
        hwjudge_put(rows, ", report moved ", result->moved);
        hwjudge_put(rows, ", off per mille ", result->off_mille);
    }
    core_buf_put_str(rows, core_str_from_cstr(hwjudge_words[result->verdict]));
}

bool hwjudge_all(core_str_t lines, core_str_t truths, hwline *line, core_buf_t *rows) {
    bool good = truths.len > 0u && truths.ptr[truths.len - 1u] == '\n';
    core_str_t text;
    while (hwjudge_next(&truths, &text)) {
        hwtruth truth;
        hwjudge_result result;
        text.len--;
        if (!hwtruth_read(text, &truth)) {
            core_buf_put_str(rows, core_str_from_cstr("BAD: a line of the truth cannot be read\n"));
            return false;
        }
        result = hwjudge_step(lines, &truth, line);
        hwjudge_row(rows, &truth, &result);
        good = good && result.verdict == HWJUDGE_GOOD;
    }
    return good && !core_buf_overflow(rows);
}

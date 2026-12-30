#include <string.h>

#include "lib/base/core/units.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/disk_words/disk_words_lines.h"
#include "systems/factory_work/run/disk_words/src/disk_words_internal.h"
#include "systems/factory_work/run/hide/hide.h"

static const char *const dwords_label_texts[] = {
    [DISK_LABEL_UNKNOWN] = "unknown",
    [DISK_LABEL_GARBAGE] = "can go",
    [DISK_LABEL_REBUILD] = "can be rebuilt",
    [DISK_LABEL_KEEP] = "keep",
};

static const char *const dwords_reason_texts[DISK_REASON_COUNT] = {
    [DISK_REASON_NONE] = "no rule matches",
    [DISK_REASON_NOT_RUN_NUMBER] = "the name is not a valid run number",
    [DISK_REASON_NO_LEDGER_ROW] = "the run is no longer in the ledger",
    [DISK_REASON_OLDER_THAN_RUN] = "the folder is older than the run of this number",
    [DISK_REASON_AT_WORK] = "the run is still at work",
    [DISK_REASON_DISCARDED] = "the run was discarded",
    [DISK_REASON_PULL_MERGED] = "the pull request is merged",
    [DISK_REASON_PULL_NOT_MERGED] = "the pull request is not merged",
    [DISK_REASON_NOT_PUBLISHED] = "the run is ready and waiting to go out",
    [DISK_REASON_FAILED] = "the run failed",
    [DISK_REASON_FACTORY_NEEDS] = "the factory needs this folder",
    [DISK_REASON_MIRROR_ASIDE] = "a copy set aside and unchanged for 7 days",
    [DISK_REASON_MIRROR_TOO_NEW] = "a copy set aside or changed in the last 7 days",
    [DISK_REASON_MIRROR_NOT_WHOLE] = "the current copy was not read whole",
    [DISK_REASON_RUN_PREPARING] = "a run is preparing",
    [DISK_REASON_REBUILDABLE] = "most of the size can be rebuilt",
    [DISK_REASON_NOT_WHOLE] = "the folder was not read to the end",
    [DISK_REASON_CHANGED] = "the folder changed since the last reading",
};

const char *disk_words_label(uint8_t label) {
    if (label >= sizeof dwords_label_texts / sizeof dwords_label_texts[0]) return "unknown";
    return dwords_label_texts[label];
}

const char *disk_words_reason(uint8_t reason) {
    if (reason >= DISK_REASON_COUNT) return "no reason known";
    return dwords_reason_texts[reason];
}

uint64_t disk_words_sat_add(uint64_t total, uint64_t more) {
    if (more > UINT64_MAX - total) return UINT64_MAX;
    return total + more;
}

uint64_t dwords_age_s(int64_t now_us, int64_t then_us) {
    static const uint64_t sec_us = UINT64_C(1000000);
    if (now_us <= then_us) return 0u;
    return ((uint64_t)now_us - (uint64_t)then_us) / sec_us;
}

bool disk_words_root_active(const disk_book *book, uint8_t root) {
    if (book == NULL || root >= DISK_BOOK_ROOTS) return false;
    return book->roots[root].state != RUN_DISK_STATE_GONE;
}

bool disk_words_row_active(const disk_book *book, const disk_book_row *row) {
    if (book == NULL || row == NULL || row->used == 0u) return false;
    return disk_words_root_active(book, row->root);
}

uint8_t disk_words_trouble(const disk_book_root *info) {
    if (info == NULL || info->state == RUN_DISK_STATE_UNREADABLE) return DISK_WORDS_NO_TROUBLE;
    if (info->level == RUN_DISK_BELOW) return DISK_WORDS_BELOW_LIMIT;
    return info->level == RUN_DISK_WARNING ? DISK_WORDS_GETTING_LOW : DISK_WORDS_NO_TROUBLE;
}

bool disk_words_next_place(const disk_book *book, uint32_t *place, uint8_t *root) {
    if (book == NULL || place == NULL || root == NULL) return false;
    while (*place < DISK_WORDS_TROUBLES * DISK_BOOK_ROOTS) {
        uint32_t wanted = DISK_WORDS_TROUBLES - 1u - *place / DISK_BOOK_ROOTS;
        uint8_t candidate = (*place % DISK_BOOK_ROOTS) & UINT8_MAX;
        (*place)++;
        if (!disk_words_root_active(book, candidate) || disk_words_trouble(&book->roots[candidate]) != wanted) continue;
        *root = candidate;
        return true;
    }
    return false;
}

bool dwords_has_any_active(const disk_book *book) {
    if (book == NULL) return false;
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) {
        if (disk_words_root_active(book, root)) return true;
    }
    return false;
}

void dwords_capital_at(core_buf_t *buf, size_t place) {
    static const char small[] = "abcdefghijklmnopqrstuvwxyz";
    static const char large[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char *found;
    if (place >= core_buf_len(buf) || buf->data[place] == '\0') return;
    found = strchr(small, buf->data[place]);
    if (found != NULL) buf->data[place] = large[found - small];
}

void disk_words_capital(core_buf_t *buf) {
    if (buf != NULL) dwords_capital_at(buf, 0);
}

void dwords_put_cstr(core_buf_t *buf, const char *words) {
    core_buf_put_str(buf, core_str_from_cstr(words));
}

void dwords_put_count_word(core_buf_t *buf, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(buf, count);
    dwords_put_cstr(buf, count == 1u ? one : many);
}

void disk_words_put_size(core_buf_t *buf, uint64_t bytes) {
    static const uint64_t one_mib = UINT64_C(1048576);
    static const uint64_t one_gib = UINT64_C(1073741824);
    uint64_t whole;
    uint64_t tenth;
    if (buf == NULL) return;
    whole = bytes / one_gib;
    tenth = ((bytes % one_gib) * CORE_DECIMAL_BASE) / one_gib;
    if (whole == 0u && tenth == 0u) {
        core_buf_put_u64(buf, bytes / one_mib);
        dwords_put_cstr(buf, " MiB");
        return;
    }
    core_buf_put_u64(buf, whole);
    if (whole < DWORDS_WHOLE_GIB) {
        core_buf_put_char(buf, '.');
        core_buf_put_u64(buf, tenth);
    }
    dwords_put_cstr(buf, " GiB");
}

enum {
    DWORDS_AGE_IN_MINUTES = 2 * CORE_SECONDS_PER_MINUTE,
    DWORDS_AGE_IN_HOURS = 2 * CORE_SECONDS_PER_HOUR,
    DWORDS_AGE_IN_DAYS = 2 * CORE_SECONDS_PER_DAY
};

void dwords_put_age(core_buf_t *buf, uint64_t age_sec) {
    if (age_sec < DWORDS_AGE_IN_MINUTES) {
        dwords_put_count_word(buf, age_sec, " s", " s");
    } else if (age_sec < DWORDS_AGE_IN_HOURS) {
        dwords_put_count_word(buf, age_sec / CORE_SECONDS_PER_MINUTE, " min", " min");
    } else if (age_sec < DWORDS_AGE_IN_DAYS) {
        dwords_put_count_word(buf, age_sec / CORE_SECONDS_PER_HOUR, " h", " h");
    } else {
        dwords_put_count_word(buf, age_sec / CORE_SECONDS_PER_DAY, " days", " days");
    }
}

void dwords_put_name(core_buf_t *buf, const char *raw, size_t len, uint8_t cut) {
    const unsigned char *bytes = (const unsigned char *)raw;
    char clean[RUN_DISK_PATH_MAX];
    size_t keep = len > sizeof clean ? sizeof clean : len;
    for (size_t idx = 0u; idx < keep; idx++) {
        unsigned char byte = bytes[idx];
        clean[idx] = raw[idx];
        if (byte < DWORDS_ASCII_MIN || byte > DWORDS_ASCII_MAX) clean[idx] = '?';
    }
    hide_put_line(buf, (core_str_t){.ptr = clean, .len = keep});
    if (cut != 0u) dwords_put_cstr(buf, "...");
}

static void dwords_put_other_place(core_buf_t *buf, const disk_book_root *info, uint8_t root) {
    size_t end = info->path_bytes > RUN_DISK_PATH_MAX ? RUN_DISK_PATH_MAX : info->path_bytes;
    size_t start;
    dwords_put_cstr(buf, "place ");
    core_buf_put_u64(buf, root);
    while (end > 0u && info->path[end - 1u] == '/') end--;
    if (end == 0u) return;
    start = end;
    while (start > 0u && info->path[start - 1u] != '/') start--;
    dwords_put_cstr(buf, " (");
    dwords_put_name(buf, info->path + start, end - start, 0u);
    core_buf_put_char(buf, ')');
}

void disk_words_put_place(core_buf_t *buf, const disk_book *book, uint8_t root) {
    if (buf == NULL || book == NULL) return;
    if (root == 0u) dwords_put_cstr(buf, "the factory's work folder");
    else if (root == DWORDS_RUNS_ROOT) dwords_put_cstr(buf, "the runs");
    else if (root == DWORDS_CACHE_ROOT) dwords_put_cstr(buf, "the caches of the runs");
    else if (root < DISK_BOOK_ROOTS) dwords_put_other_place(buf, &book->roots[root], root);
}

bool dwords_names_a_run(const disk_book_row *row) {
    if (row->root != DWORDS_RUNS_ROOT || row->hidden != 0u || row->cut != 0u) return false;
    if (row->name_bytes == 0u || row->name_bytes > RUN_DISK_NAME_MAX || row->name[0] == '0') return false;
    for (size_t index = 0u; index < row->name_bytes; index++) {
        const unsigned char letter = (unsigned char)row->name[index];
        if (letter < '0' || letter > '9') return false;
    }
    return true;
}

void disk_words_put_row_name(core_buf_t *buf, const disk_book_row *row) {
    size_t keep;
    if (buf == NULL || row == NULL) return;
    keep = row->name_bytes > RUN_DISK_NAME_MAX ? RUN_DISK_NAME_MAX : row->name_bytes;
    if (row->hidden != 0u) {
        dwords_put_cstr(buf, "a private folder");
        return;
    }
    if (dwords_names_a_run(row)) dwords_put_cstr(buf, "run ");
    dwords_put_name(buf, row->name, keep, row->cut);
}

void dwords_line_begin(dwords_out *out) {
    CORE_BUF_START(&out->buf, out->line);
    if (core_buf_len(out->text) > 0u) core_buf_put_char(&out->buf, '\n');
}

void dwords_line_flush(dwords_out *out) {
    core_str_t line = core_buf_str(&out->buf);
    dwords_capital_at(&out->buf, core_buf_len(out->text) > 0u ? 1u : 0u);
    if (line.len == 0u || core_buf_overflow(&out->buf)) return;
    if (core_buf_len(out->text) > out->limit) return;
    if (line.len > out->limit - core_buf_len(out->text)) return;
    core_buf_put_str(out->text, line);
}

bool dwords_line_fits(const dwords_out *out, size_t extra) {
    size_t used = core_buf_len(out->text);
    size_t need = core_buf_len(&out->buf);
    if (core_buf_overflow(&out->buf) || used > out->limit) return false;
    return need <= out->limit - used && extra <= out->limit - used - need;
}

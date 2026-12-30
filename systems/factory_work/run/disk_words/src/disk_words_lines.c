#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/disk_words/disk_words_lines.h"
#include "systems/factory_work/run/disk_words/src/disk_words_internal.h"

static bool dwords_find_last_read(const disk_book *book, int64_t *latest_out) {
    bool found = false;
    int64_t latest = 0;
    if (book == NULL) return false;
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        const disk_book_row *row = &book->rows[idx];
        if (!disk_words_row_active(book, row) || row->read_us <= 0) continue;
        if (!found || row->read_us > latest) latest = row->read_us;
        found = true;
    }
    *latest_out = latest;
    return found;
}

static void dwords_put_watch_state(core_buf_t *buf, const disk_words_view *view) {
    dwords_put_cstr(buf, "the disk watch is on");
    if (view->looking != 0u) {
        dwords_put_cstr(buf, " and at work");
        return;
    }
    if (view->failures == 0u) return;
    if (view->failures == 1u) {
        dwords_put_cstr(buf, ", the last try failed");
        return;
    }
    dwords_put_cstr(buf, ", the last ");
    core_buf_put_u64(buf, view->failures);
    dwords_put_cstr(buf, " tries failed");
}

static void dwords_put_ago(core_buf_t *buf, uint64_t age_sec, const char *before, const char *after) {
    if (age_sec == 0u) return;
    dwords_put_cstr(buf, before);
    dwords_put_age(buf, age_sec);
    dwords_put_cstr(buf, after);
}

static void dwords_put_watch_on(core_buf_t *buf, const disk_words_view *view) {
    int64_t latest = 0;
    uint64_t age_sec;
    bool has_read = dwords_find_last_read(view->book, &latest);
    dwords_put_watch_state(buf, view);
    if (!has_read) {
        dwords_put_cstr(buf, ", no folder was read yet");
        return;
    }
    if (view->last_read_us > 0) latest = view->last_read_us;
    age_sec = dwords_age_s(view->now_us, latest);
    dwords_put_cstr(buf, age_sec == 0u ? ", the last folder was read just now" : ", the last folder was read");
    dwords_put_ago(buf, age_sec, " ", " ago");
}

void disk_words_put_watch(core_buf_t *buf, const disk_words_view *view) {
    if (buf == NULL || view == NULL) return;
    if (view->watch == RUN_DISK_WATCH_ON) {
        dwords_put_watch_on(buf, view);
        return;
    }
    dwords_put_cstr(buf, "the disk watch is off");
    if (view->watch == RUN_DISK_WATCH_NO_PROGRAM) {
        dwords_put_cstr(buf, ": the program factory-disk is missing");
    } else if (view->watch == RUN_DISK_WATCH_WORK_LONG) {
        dwords_put_cstr(buf, ": the path of the work folder is too long");
    }
}

static void dwords_put_place_tail(core_buf_t *buf, const disk_book_root *info, int64_t now_us) {
    uint64_t left_sec = 0u;
    if (info->floor == 0u) {
        dwords_put_cstr(buf, ", no limit");
    } else {
        dwords_put_cstr(buf, ", limit ");
        disk_words_put_size(buf, info->floor);
    }
    if (info->state == RUN_DISK_STATE_UNREADABLE || info->free <= info->floor) return;
    if (!disk_book_left_s(info, info->free, now_us, &left_sec)) return;
    dwords_put_cstr(buf, ", at this pace the limit is reached in about ");
    dwords_put_age(buf, left_sec);
}

static void dwords_put_place_head(core_buf_t *buf, const disk_book_root *info, int64_t now_us) {
    if (info->state == RUN_DISK_STATE_UNREADABLE) {
        dwords_put_cstr(buf, ": cannot be read");
        dwords_put_ago(buf, dwords_age_s(now_us, info->seen_us), " (", " ago)");
        dwords_put_cstr(buf, ", last known free ");
        disk_words_put_size(buf, info->free);
        dwords_put_cstr(buf, " of ");
        disk_words_put_size(buf, info->size);
        return;
    }
    dwords_put_cstr(buf, ": ");
    disk_words_put_size(buf, info->free);
    dwords_put_cstr(buf, " free of ");
    disk_words_put_size(buf, info->size);
    dwords_put_ago(buf, dwords_age_s(now_us, info->seen_us), " (", " ago)");
}

void disk_words_put_place_line(core_buf_t *buf, const disk_words_view *view, uint8_t root) {
    const disk_book_root *info;
    if (buf == NULL || view == NULL || view->book == NULL || root >= DISK_BOOK_ROOTS) return;
    info = &view->book->roots[root];
    if (disk_words_trouble(info) == DISK_WORDS_BELOW_LIMIT) dwords_put_cstr(buf, "Low space, below the limit: ");
    if (disk_words_trouble(info) == DISK_WORDS_GETTING_LOW) dwords_put_cstr(buf, "Space is getting low: ");
    disk_words_put_place(buf, view->book, root);
    dwords_put_place_head(buf, info, view->now_us);
    dwords_put_place_tail(buf, info, view->now_us);
}

static dwords_place_sum dwords_count_place(const disk_book *book, uint8_t root) {
    dwords_place_sum sum = {0};
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        const disk_book_row *row = &book->rows[idx];
        if (!disk_words_row_active(book, row) || row->root != root) continue;
        sum.listed++;
        if (row->read_us == 0) {
            sum.unread++;
            continue;
        }
        sum.bytes = disk_words_sat_add(sum.bytes, row->bytes);
        if (row->state != RUN_DISK_STATE_WHOLE) sum.partial = true;
    }
    return sum;
}

static void dwords_put_total_read(core_buf_t *buf, const dwords_place_sum *sum) {
    if (sum->listed > sum->unread) {
        dwords_put_cstr(buf, sum->partial ? ", at least " : ", ");
        disk_words_put_size(buf, sum->bytes);
    }
    if (sum->unread == 0u) return;
    dwords_put_cstr(buf, ", ");
    core_buf_put_u64(buf, sum->unread);
    dwords_put_cstr(buf, " not measured yet");
}

static void dwords_put_total_rest(core_buf_t *buf, const disk_book_root *info, const dwords_place_sum *sum) {
    uint64_t used = info->size > info->free ? info->size - info->free : 0u;
    if (used <= sum->bytes) return;
    dwords_put_cstr(buf, sum->partial || sum->unread > 0u ? ", at most " : ", ");
    disk_words_put_size(buf, used - sum->bytes);
    dwords_put_cstr(buf, " of what is used on this disk is not in this list");
}

void disk_words_put_total_tail(core_buf_t *buf, const disk_book *book, uint8_t root) {
    dwords_place_sum sum;
    if (buf == NULL || !disk_words_root_active(book, root)) return;
    sum = dwords_count_place(book, root);
    if (sum.listed == 0u) return;
    dwords_put_count_word(buf, sum.listed, " folder listed", " folders listed");
    dwords_put_total_read(buf, &sum);
    dwords_put_total_rest(buf, &book->roots[root], &sum);
}

void disk_words_put_row_size(core_buf_t *buf, const disk_book_row *row) {
    if (buf == NULL || row == NULL) return;
    if (row->state != RUN_DISK_STATE_WHOLE) dwords_put_cstr(buf, "at least ");
    disk_words_put_size(buf, row->bytes);
}

void disk_words_put_row_where(core_buf_t *buf, const disk_words_view *view, const disk_book_row *row) {
    if (buf == NULL || view == NULL || view->book == NULL || row == NULL) return;
    disk_words_put_place(buf, view->book, row->root);
    if (row->label != DISK_LABEL_UNKNOWN && row->label != DISK_LABEL_KEEP) {
        dwords_put_cstr(buf, ", ");
        dwords_put_cstr(buf, disk_words_label(row->label));
    }
    dwords_put_ago(buf, dwords_age_s(view->now_us, row->read_us), ", read ", " ago");
}

void disk_words_put_garbage_head(core_buf_t *buf, uint32_t count, uint64_t bytes) {
    if (buf == NULL) return;
    if (count == 0u) {
        dwords_put_cstr(buf, "no folder can go, by fixed rules");
        return;
    }
    dwords_put_cstr(buf, "can go, by fixed rules: ");
    dwords_put_count_word(buf, count, " folder, ", " folders, ");
    disk_words_put_size(buf, bytes);
}

void disk_words_put_garbage_where(core_buf_t *buf, const disk_book *book, const disk_book_row *row) {
    if (buf == NULL || book == NULL || row == NULL) return;
    disk_words_put_place(buf, book, row->root);
    dwords_put_cstr(buf, ", ");
    dwords_put_cstr(buf, disk_words_reason(row->reason));
    if (row->run_id == 0u || row->hidden != 0u || dwords_names_a_run(row)) return;
    dwords_put_cstr(buf, ", run ");
    core_buf_put_u64(buf, row->run_id);
}

void disk_words_put_more(core_buf_t *buf, uint32_t count, uint64_t bytes) {
    if (buf == NULL || count == 0u) return;
    dwords_put_cstr(buf, "and ");
    core_buf_put_u64(buf, count);
    dwords_put_cstr(buf, " more, ");
    disk_words_put_size(buf, bytes);
    dwords_put_cstr(buf, " together");
}

uint64_t disk_words_growth(const disk_book_row *row) {
    static const uint64_t one_mib = UINT64_C(1048576);
    uint64_t rate = row == NULL ? 0u : disk_book_growth(row);
    return rate < one_mib ? 0u : rate;
}

static bool dwords_better(const disk_words_cursor *left, const disk_words_cursor *right) {
    if (left->value != right->value) return left->value > right->value;
    if (left->hidden != right->hidden) return left->hidden < right->hidden;
    return left->tie < right->tie;
}

static bool dwords_row_value(const disk_book *book, const disk_book_row *row, uint8_t kind, uint64_t *val_out) {
    if (!disk_words_row_active(book, row)) return false;
    *val_out = 0u;
    if ((row->read_us == 0) != (kind == DISK_WORDS_WALK_UNREAD)) return false;
    if (kind == DISK_WORDS_WALK_UNREAD) return true;
    if (kind == DISK_WORDS_WALK_GROWING) {
        *val_out = disk_words_growth(row);
        return *val_out > 0u;
    }
    if (kind == DISK_WORDS_WALK_GARBAGE && row->label != DISK_LABEL_GARBAGE) return false;
    *val_out = row->bytes;
    return true;
}

static disk_words_cursor dwords_cursor_at(const disk_book_row *row, uint32_t idx) {
    bool hidden = row->hidden != 0u;
    return (disk_words_cursor){.tie = hidden ? idx : row->number, .row_idx = idx, .valid = 1u, .hidden = hidden ? 1u : 0u};
}

bool disk_words_next_row(const disk_book *book, uint8_t kind, const disk_words_cursor *prev, disk_words_cursor *best) {
    if (book == NULL || best == NULL) return false;
    best->valid = 0u;
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        const disk_book_row *row = &book->rows[idx];
        disk_words_cursor cur = dwords_cursor_at(row, idx);
        if (!dwords_row_value(book, row, kind, &cur.value)) continue;
        if (prev != NULL && prev->valid != 0u && !dwords_better(prev, &cur)) continue;
        if (best->valid == 0u || dwords_better(&cur, best)) *best = cur;
    }
    return best->valid != 0u;
}

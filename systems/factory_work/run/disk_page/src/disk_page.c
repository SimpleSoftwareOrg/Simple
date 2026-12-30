#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/disk_words/disk_words_lines.h"

enum {
    DPAGE_LARGEST_MAX = 10,
    DPAGE_UNREAD_MAX = 3,
    DPAGE_GARBAGE_MAX = 6,
    DPAGE_NAME_STRETCH = 24
};

typedef struct dpage_sum {
    uint64_t bytes;
    uint32_t count;
} dpage_sum;

static const char dpage_not_read[] = "size not read yet";

typedef struct dpage_ctx {
    json_writer_t *writer;
    const disk_words_view *view;
    core_buf_t *words;
    size_t used;
    uint32_t unread_total;
    dpage_sum garbage;
    bool has_read;
} dpage_ctx;

static void dpage_put_str(dpage_ctx *ctx, const char *key, core_str_t val) {
    json_w_key(ctx->writer, core_str_from_cstr(key));
    json_w_string(ctx->writer, val);
    ctx->used += val.len;
}

static void dpage_put_words(dpage_ctx *ctx, const char *key) {
    dpage_put_str(ctx, key, core_buf_str(ctx->words));
}

static void dpage_put_said(dpage_ctx *ctx, const char *key) {
    disk_words_capital(ctx->words);
    dpage_put_words(ctx, key);
}

static void dpage_cut_long_stretch(core_buf_t *words) {
    core_str_t name = core_buf_str(words);
    size_t stretch = 0u;
    for (size_t index = 0u; index < name.len; index++) {
        stretch = name.ptr[index] == ' ' || name.ptr[index] == '-' ? 0u : stretch + 1u;
        if (stretch <= DPAGE_NAME_STRETCH) continue;
        core_buf_truncate(words, index);
        core_buf_put_str(words, core_str_from_cstr("..."));
        return;
    }
}

static void dpage_write_name(dpage_ctx *ctx, const disk_book_row *row) {
    core_buf_truncate(ctx->words, 0);
    disk_words_put_row_name(ctx->words, row);
    dpage_cut_long_stretch(ctx->words);
}

static void dpage_put_name(dpage_ctx *ctx, const disk_book_row *row) {
    dpage_write_name(ctx, row);
    if (row->hidden != 0u) disk_words_capital(ctx->words);
    dpage_put_words(ctx, "n");
}

static void dpage_begin_item(dpage_ctx *ctx) {
    json_w_begin_object(ctx->writer);
    json_w_key(ctx->writer, core_str_from_cstr("id"));
    json_w_string(ctx->writer, core_buf_str(ctx->words));
    core_buf_truncate(ctx->words, 0);
}

static void dpage_begin_numbered(dpage_ctx *ctx, char kind, uint64_t number) {
    core_buf_truncate(ctx->words, 0);
    core_buf_put_char(ctx->words, kind);
    core_buf_put_u64(ctx->words, number);
    dpage_begin_item(ctx);
}

static void dpage_begin_more(dpage_ctx *ctx) {
    core_buf_truncate(ctx->words, 0);
    core_buf_put_str(ctx->words, core_str_from_cstr("more"));
    dpage_begin_item(ctx);
}

static void dpage_begin_row(dpage_ctx *ctx, const disk_book_row *row) {
    if (row->hidden != 0u) {
        dpage_begin_numbered(ctx, 'h', (uint64_t)(row - ctx->view->book->rows));
        return;
    }
    dpage_begin_numbered(ctx, 'f', row->number);
}

static void dpage_put_empty(dpage_ctx *ctx, const char *state) {
    json_w_begin_object(ctx->writer);
    dpage_put_str(ctx, "state", core_str_from_cstr(state));
    json_w_key(ctx->writer, core_str_from_cstr("places"));
    json_w_begin_array(ctx->writer);
    json_w_end_array(ctx->writer);
    dpage_put_str(ctx, "note", (core_str_t){"", 0u});
    json_w_key(ctx->writer, core_str_from_cstr("largest"));
    json_w_begin_array(ctx->writer);
    json_w_end_array(ctx->writer);
    dpage_put_str(ctx, "garbage", (core_str_t){"", 0u});
    json_w_key(ctx->writer, core_str_from_cstr("rows"));
    json_w_begin_array(ctx->writer);
    json_w_end_array(ctx->writer);
    json_w_end_object(ctx->writer);
}

static bool dpage_fits(const dpage_ctx *ctx, size_t need) {
    return ctx->used <= DISK_PAGE_BYTES && need <= DISK_PAGE_BYTES - ctx->used;
}

static void dpage_scan(dpage_ctx *ctx) {
    const disk_book *book = ctx->view->book;
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        const disk_book_row *row = &book->rows[idx];
        if (!disk_words_row_active(book, row)) continue;
        if (row->read_us == 0) {
            ctx->unread_total++;
            continue;
        }
        ctx->has_read = true;
        if (row->label != DISK_LABEL_GARBAGE) continue;
        ctx->garbage.count++;
        ctx->garbage.bytes = disk_words_sat_add(ctx->garbage.bytes, row->bytes);
    }
}

static void dpage_garbage_head_text(core_buf_t *words, const dpage_sum *total) {
    core_buf_truncate(words, 0);
    disk_words_put_garbage_head(words, total->count, total->bytes);
    if (total->count > 0u) core_buf_put_str(words, core_str_from_cstr(". Nothing is deleted from here."));
}

static void dpage_more_garbage_text(core_buf_t *words, const dpage_sum *rem) {
    core_buf_truncate(words, 0);
    disk_words_put_more(words, rem->count, rem->bytes);
}

static void dpage_fmt_largest_where(dpage_ctx *ctx, const disk_book_row *row) {
    uint64_t rate = disk_words_growth(row);
    core_buf_truncate(ctx->words, 0);
    disk_words_put_row_where(ctx->words, ctx->view, row);
    if (rate == 0u) return;
    core_buf_put_str(ctx->words, core_str_from_cstr(", grows "));
    disk_words_put_size(ctx->words, rate);
    core_buf_put_str(ctx->words, core_str_from_cstr("/h"));
}

static void dpage_emit_largest_row(dpage_ctx *ctx, const disk_book_row *row) {
    dpage_begin_row(ctx, row);
    disk_words_put_row_size(ctx->words, row);
    dpage_put_said(ctx, "s");
    dpage_put_name(ctx, row);
    dpage_fmt_largest_where(ctx, row);
    dpage_put_said(ctx, "w");
    json_w_end_object(ctx->writer);
}

static void dpage_emit_unread_row(dpage_ctx *ctx, const disk_book_row *row) {
    dpage_begin_row(ctx, row);
    core_buf_put_str(ctx->words, core_str_from_cstr(dpage_not_read));
    dpage_put_said(ctx, "s");
    dpage_put_name(ctx, row);
    core_buf_truncate(ctx->words, 0);
    disk_words_put_place(ctx->words, ctx->view->book, row->root);
    dpage_put_said(ctx, "w");
    json_w_end_object(ctx->writer);
}

static void dpage_put_largest_read(dpage_ctx *ctx) {
    disk_words_cursor prev = {0};
    for (uint32_t pos = 0u; pos < DPAGE_LARGEST_MAX; pos++) {
        disk_words_cursor best = {0};
        if (!disk_words_next_row(ctx->view->book, DISK_WORDS_WALK_LARGEST, &prev, &best)) return;
        dpage_emit_largest_row(ctx, &ctx->view->book->rows[best.row_idx]);
        prev = best;
    }
}

static void dpage_emit_unread_more(dpage_ctx *ctx, uint32_t left) {
    if (left == 0u) return;
    dpage_begin_more(ctx);
    dpage_put_str(ctx, "s", (core_str_t){"", 0u});
    dpage_put_str(ctx, "n", (core_str_t){"", 0u});
    core_buf_truncate(ctx->words, 0);
    core_buf_put_str(ctx->words, core_str_from_cstr("and "));
    core_buf_put_u64(ctx->words, left);
    core_buf_put_str(ctx->words, core_str_from_cstr(" more, "));
    core_buf_put_str(ctx->words, core_str_from_cstr(dpage_not_read));
    dpage_put_said(ctx, "w");
    json_w_end_object(ctx->writer);
}

static void dpage_put_largest_unread(dpage_ctx *ctx) {
    disk_words_cursor prev = {0};
    uint32_t listed = 0u;
    while (listed < DPAGE_UNREAD_MAX) {
        disk_words_cursor best = {0};
        if (!disk_words_next_row(ctx->view->book, DISK_WORDS_WALK_UNREAD, &prev, &best)) break;
        dpage_emit_unread_row(ctx, &ctx->view->book->rows[best.row_idx]);
        prev = best;
        listed++;
    }
    dpage_emit_unread_more(ctx, ctx->unread_total - listed);
}

static dpage_sum dpage_rem_sum(const dpage_sum *total, const dpage_sum *listed) {
    return (dpage_sum){
        .count = total->count - listed->count,
        .bytes = total->bytes > listed->bytes ? total->bytes - listed->bytes : 0u,
    };
}

static size_t dpage_measure_garbage(dpage_ctx *ctx, const disk_book_row *row) {
    size_t total;
    core_buf_truncate(ctx->words, 0);
    disk_words_put_row_size(ctx->words, row);
    total = core_buf_len(ctx->words);
    dpage_write_name(ctx, row);
    total += core_buf_len(ctx->words);
    core_buf_truncate(ctx->words, 0);
    disk_words_put_garbage_where(ctx->words, ctx->view->book, row);
    return total + core_buf_len(ctx->words);
}

static void dpage_emit_garbage_row(dpage_ctx *ctx, const disk_book_row *row) {
    dpage_begin_row(ctx, row);
    disk_words_put_row_size(ctx->words, row);
    dpage_put_said(ctx, "s");
    dpage_put_name(ctx, row);
    core_buf_truncate(ctx->words, 0);
    disk_words_put_garbage_where(ctx->words, ctx->view->book, row);
    dpage_put_said(ctx, "w");
    json_w_end_object(ctx->writer);
}

static void dpage_put_garbage_more(dpage_ctx *ctx, const dpage_sum *rem) {
    if (rem->count == 0u) return;
    dpage_begin_more(ctx);
    dpage_more_garbage_text(ctx->words, rem);
    dpage_put_said(ctx, "w");
    json_w_end_object(ctx->writer);
}

static dpage_sum dpage_add_sum(const dpage_sum *listed, const disk_book_row *row) {
    return (dpage_sum){
        .count = listed->count + 1u,
        .bytes = disk_words_sat_add(listed->bytes, row->bytes),
    };
}

static bool dpage_step_garbage(dpage_ctx *ctx, dpage_sum *listed, disk_words_cursor *prev) {
    disk_words_cursor best = {0};
    const disk_book_row *row;
    dpage_sum next;
    dpage_sum rem;
    if (!disk_words_next_row(ctx->view->book, DISK_WORDS_WALK_GARBAGE, prev, &best)) return false;
    row = &ctx->view->book->rows[best.row_idx];
    next = dpage_add_sum(listed, row);
    rem = dpage_rem_sum(&ctx->garbage, &next);
    size_t row_len = dpage_measure_garbage(ctx, row);
    dpage_more_garbage_text(ctx->words, &rem);
    if (!dpage_fits(ctx, row_len + core_buf_len(ctx->words))) return false;
    dpage_emit_garbage_row(ctx, row);
    *listed = next;
    *prev = best;
    return true;
}

static void dpage_put_garbage_rows(dpage_ctx *ctx) {
    disk_words_cursor prev = {0};
    dpage_sum listed = {0};
    dpage_sum rem;
    json_w_key(ctx->writer, core_str_from_cstr("rows"));
    json_w_begin_array(ctx->writer);
    while (listed.count < DPAGE_GARBAGE_MAX && listed.count < ctx->garbage.count) {
        if (!dpage_step_garbage(ctx, &listed, &prev)) break;
    }
    rem = dpage_rem_sum(&ctx->garbage, &listed);
    dpage_put_garbage_more(ctx, &rem);
    json_w_end_array(ctx->writer);
}

static void dpage_put_places(dpage_ctx *ctx) {
    json_w_key(ctx->writer, core_str_from_cstr("places"));
    json_w_begin_array(ctx->writer);
    uint32_t place = 0u;
    uint8_t root = 0u;
    while (disk_words_next_place(ctx->view->book, &place, &root)) {
        dpage_begin_numbered(ctx, 'p', root);
        disk_words_put_place_line(ctx->words, ctx->view, root);
        dpage_put_said(ctx, "t");
        core_buf_truncate(ctx->words, 0);
        disk_words_put_total_tail(ctx->words, ctx->view->book, root);
        dpage_put_said(ctx, "u");
        json_w_end_object(ctx->writer);
    }
    json_w_end_array(ctx->writer);
}

static void dpage_put_largest(dpage_ctx *ctx) {
    json_w_key(ctx->writer, core_str_from_cstr("largest"));
    json_w_begin_array(ctx->writer);
    dpage_put_largest_read(ctx);
    dpage_put_largest_unread(ctx);
    json_w_end_array(ctx->writer);
}

static bool dpage_is_unread(const dpage_ctx *ctx) {
    return ctx->unread_total > 0u && !ctx->has_read;
}

static void dpage_put_on(dpage_ctx *ctx) {
    static const char note_text[] = "No folder has a size yet. They are read one at a time, and wait while the disk is busy.";
    core_str_t note;
    dpage_scan(ctx);
    json_w_begin_object(ctx->writer);
    core_buf_truncate(ctx->words, 0);
    disk_words_put_watch(ctx->words, ctx->view);
    dpage_put_said(ctx, "state");
    dpage_put_places(ctx);
    note = dpage_is_unread(ctx) ? core_str_from_cstr(note_text) : (core_str_t){"", 0u};
    dpage_put_str(ctx, "note", note);
    dpage_put_largest(ctx);
    dpage_garbage_head_text(ctx->words, &ctx->garbage);
    dpage_put_said(ctx, "garbage");
    dpage_put_garbage_rows(ctx);
    json_w_end_object(ctx->writer);
}

disk_page_parts disk_page_has(const disk_words_view *view) {
    dpage_ctx ctx = {.view = view};
    disk_page_parts has = {.watched = view != NULL && view->book != NULL && view->watch == RUN_DISK_WATCH_ON};
    if (!has.watched) return has;
    dpage_scan(&ctx);
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) has.places = has.places || disk_words_root_active(view->book, root);
    has.note = dpage_is_unread(&ctx);
    has.folders = ctx.has_read;
    has.garbage = ctx.garbage.count > 0u;
    return has;
}

void disk_page_put(json_writer_t *writer, const disk_words_view *view, core_buf_t *words) {
    dpage_ctx ctx = {.writer = writer, .view = view, .words = words};
    if (writer == NULL || words == NULL || words->cap < DISK_PAGE_WORDS || words->data == NULL) return;
    if (view == NULL || view->book == NULL) {
        dpage_put_empty(&ctx, "The disk is not watched by this factory");
        return;
    }
    if (view->watch != RUN_DISK_WATCH_ON) {
        core_buf_truncate(words, 0);
        disk_words_put_watch(words, view);
        disk_words_capital(words);
        dpage_put_empty(&ctx, core_buf_cstr(words));
        return;
    }
    dpage_put_on(&ctx);
}

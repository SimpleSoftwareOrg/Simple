#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"

typedef struct troubles_log {
    rows *builder;
    uint32_t count;
    bool gone_told;
    bool running_told;
    bool undated_told;
    uint8_t reserved[1];
} troubles_log;

static void troubles_put(troubles_log *log, const char *why) {
    char place[NIGHT_TROUBLE_BYTES];
    core_buf_t identity;
    CORE_BUF_START(&identity, place);
    log->count++;
    core_buf_put_str(&identity, core_str_from_cstr("trouble-"));
    core_buf_put_u64(&identity, log->count);
    rows_begin(log->builder, NIGHT_SHAPE_TROUBLE);
    rows_text_data(log->builder, NIGHT_KEY_ROW, core_buf_str(&identity));
    night_put_word(log->builder, NIGHT_KEY_WHY, why);
}

static void troubles_once(troubles_log *log, bool found, bool *told, const char *why) {
    if (!found || *told) return;
    troubles_put(log, why);
    *told = true;
}

static bool troubles_named_before(const night_ctx *ctx, uint32_t limit, core_str_t name) {
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    for (uint32_t index = 0; index < limit && rows_data_next(&ctx->shifts, &place); index++) {
        if (!night_bit(ctx->shift_orphan_bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){&ctx->shifts, place}, "event_title", digits), name)) return true;
    }
    return false;
}

static void troubles_elsewhere(troubles_log *log, const night_ctx *ctx, uint32_t index, rows_place place) {
    static const night_copy title[] = {{.name = "event_title", .key = NIGHT_KEY_TITLE}};
    static const night_cells title_all = {title, sizeof title / sizeof *title, {0}};
    char digits[ROWS_DIGITS_BYTES];
    night_slot slot = {&ctx->shifts, place};
    if (troubles_named_before(ctx, index, night_read_cell(ctx, slot, "event_title", digits))) return;
    troubles_put(log, "elsewhere");
    night_put_cells(log->builder, ctx, slot, &title_all);
}

static void troubles_put_unread(troubles_log *log, const night_ctx *ctx) {
    bool running = ctx->running_state == NIGHT_FAILED;
    if (running) troubles_put(log, "running_unread");
    if (ctx->shifts_state == NIGHT_FAILED) troubles_put(log, running ? "shifts_unread_too" : "shifts_unread");
}

void night_troubles_put(rows *builder, const night_ctx *ctx) {
    troubles_log log = {.builder = builder};
    rows_place place = {0};
    if (ctx->calendar_state != NIGHT_READ) {
        troubles_put(&log, "calendar_unread");
        return;
    }
    troubles_put_unread(&log, ctx);
    if (ctx->shifts_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shifts, &place); index++) {
        bool orphan = night_bit(ctx->shift_orphan_bits, index);
        troubles_once(&log, night_bit(ctx->shift_missing_bits, index) || (orphan && ctx->rest == 0), &log.gone_told, "event_gone");
        troubles_once(&log, night_bit(ctx->shift_running_bits, index), &log.running_told, "event_gone_running");
        troubles_once(&log, night_bit(ctx->shift_undated_bits, index), &log.undated_told, "event_gone_undated");
        if (orphan && ctx->rest > 0) troubles_elsewhere(&log, ctx, index, place);
    }
}

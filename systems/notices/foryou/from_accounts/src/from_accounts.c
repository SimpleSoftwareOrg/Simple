#include "systems/notices/foryou/from_accounts/from_accounts.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "systems/notices/foryou/from_accounts/src/from_accounts_internal.h"

enum { SUBJECT_WINDOW_AT = sizeof(uint64_t), SUBJECT_GROUP_AT = SUBJECT_WINDOW_AT + sizeof(uint32_t) };

static const int64_t MAX_RESET_MS = (int64_t)UINT32_MAX * CORE_MILLIS_PER_SECOND;
static const uint32_t RAISE_FIXED_BYTES = 80u;
static const uint32_t OVER_FIXED_BYTES = 32u;

_Static_assert(sizeof(notice_raise) == 80u, "notice_raise size");
_Static_assert(sizeof(notice_over) == 32u, "notice_over size");

typedef struct raise_spec {
    uint16_t kind;
    uint32_t window;
    uint32_t until_s;
    bool until_known;
    uint8_t proposal;
    uint8_t can_undo;
} raise_spec;

typedef struct raise_ctx {
    const from_accounts_fact *fact;
    const raise_spec *spec;
    const notice_kind_row *row;
    notice_raise *raise;
} raise_ctx;

void from_accounts_subject(uint64_t account, uint32_t window, uint32_t group, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memcpy(subject, &account, sizeof account);
    memcpy(subject + SUBJECT_WINDOW_AT, &window, sizeof window);
    memcpy(subject + SUBJECT_GROUP_AT, &group, sizeof group);
}

static from_accounts_rc check_common(const from_accounts_fact *fact, const from_accounts_out *out) {
    if (fact == NULL || out == NULL) return FROM_ACCOUNTS_BAD_ARG;
    if (fact->account == 0) return FROM_ACCOUNTS_NO_ACCOUNT;
    if (fact->owner == 0) return FROM_ACCOUNTS_NO_OWNER;
    if (fact->source == 0 || fact->source > (uint64_t)INT64_MAX) return FROM_ACCOUNTS_BAD_SOURCE;
    if (fact->source_system == 0 || fact->source_system > NOTICE_SYSTEM_MOST) return FROM_ACCOUNTS_BAD_SOURCE;
    return FROM_ACCOUNTS_OK;
}

static bool time_pair_ok(const from_accounts_fact *fact) {
    return fact->until_known ? fact->until_s != 0 : fact->until_s == 0;
}

static from_accounts_rc empty_reset_s(const emptyrule_time *reset, bool *known, uint32_t *seconds) {
    *known = false;
    *seconds = 0;
    if (!reset->known) return FROM_ACCOUNTS_OK;
    if (reset->at_ms < CORE_MILLIS_PER_SECOND || reset->at_ms > MAX_RESET_MS) return FROM_ACCOUNTS_BAD_TIME;
    uint64_t divided = (uint64_t)(reset->at_ms / CORE_MILLIS_PER_SECOND);
    if (divided == 0 || !core_narrow_u32(divided, seconds)) return FROM_ACCOUNTS_BAD_TIME;
    *known = true;
    return FROM_ACCOUNTS_OK;
}

static from_accounts_rc emit_over(const from_accounts_fact *fact, uint16_t kind, uint32_t window, from_accounts_out *out) {
    notice_over over = {0};
    from_accounts_subject(fact->account, window, fact->group, over.subject);
    over.source = fact->source;
    over.person = 0;
    over.kind = kind;
    over.source_system = fact->source_system;
    over.how = NOTICE_HOW_OVER;
    memcpy(out->bytes, &over, sizeof over);
    out->event = FROM_ACCOUNTS_EVENT_OVER;
    out->kind = kind;
    out->bytes_len = OVER_FIXED_BYTES;
    return FROM_ACCOUNTS_OK;
}

static bool start_part(from_accounts_out *out, uint32_t offset, uint16_t room, from_accounts_writer *writer) {
    writer->bytes = out->bytes + offset;
    writer->room = room;
    writer->used = 0;
    writer->failed = false;
    return offset <= FROM_ACCOUNTS_PAYLOAD_MOST && room <= FROM_ACCOUNTS_PAYLOAD_MOST - offset;
}

static uint16_t write_title_part(from_accounts_out *out, uint32_t offset, const from_accounts_fact *fact, bool *valid) {
    from_accounts_writer writer;
    if (!start_part(out, offset, NOTICE_TITLE_MOST, &writer)) {
        *valid = false;
        return 0;
    }
    from_accounts_write_title(&writer, fact);
    *valid = !writer.failed && writer.used > 0;
    return writer.used;
}

static uint16_t write_words_part(from_accounts_out *out, uint32_t offset, const raise_ctx *ctx, bool *valid) {
    from_accounts_writer writer;
    if (!start_part(out, offset, NOTICE_WORDS_MOST, &writer)) {
        *valid = false;
        return 0;
    }
    from_accounts_write_words(&writer, ctx->fact, ctx->spec->kind, ctx->spec->until_known);
    *valid = !writer.failed;
    return writer.used;
}

static uint16_t write_choices_part(from_accounts_out *out, uint32_t offset, const notice_kind_row *row, bool *valid) {
    from_accounts_writer writer;
    if (!start_part(out, offset, NOTICE_CHOICES_BYTES_MOST, &writer)) {
        *valid = false;
        return 0;
    }
    from_accounts_write_choices(&writer, row);
    *valid = !writer.failed;
    return writer.used;
}

static from_accounts_rc write_tail(const raise_ctx *ctx, from_accounts_out *out) {
    bool valid = false;
    uint32_t offset = RAISE_FIXED_BYTES;
    ctx->raise->title_bytes = write_title_part(out, offset, ctx->fact, &valid);
    if (!valid) return FROM_ACCOUNTS_BAD_TEXT;
    offset += ctx->raise->title_bytes;
    ctx->raise->words_bytes = write_words_part(out, offset, ctx, &valid);
    if (!valid) return FROM_ACCOUNTS_BAD_TEXT;
    offset += ctx->raise->words_bytes;
    ctx->raise->choices_bytes = write_choices_part(out, offset, ctx->row, &valid);
    if (!valid) return FROM_ACCOUNTS_BAD_TEXT;
    out->bytes_len = offset + ctx->raise->choices_bytes;
    return FROM_ACCOUNTS_OK;
}

static uint8_t raise_facts(const raise_spec *spec, const from_accounts_fact *fact) {
    uint8_t facts = 0;
    bool no_end_kind = spec->kind == NOTICE_KIND_MONEY_LIMIT_REACHED;
    if (!no_end_kind && !spec->until_known) facts |= NOTICE_FACT_UNTIL_NOT_KNOWN;
    if (!fact->holds_up_known) facts |= NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    return facts;
}

static void fill_raise(const raise_ctx *ctx) {
    const from_accounts_fact *fact = ctx->fact;
    const raise_spec *spec = ctx->spec;
    *ctx->raise = (notice_raise){
        .source = fact->source, .opens_number = fact->account, .person = fact->owner,
        .place = fact->place, .until_s = spec->until_known ? spec->until_s : 0,
        .holds_up = fact->holds_up_known ? fact->holds_up : 0, .project = fact->project,
        .kind = spec->kind, .source_system = fact->source_system, .opens = NOTICE_KINDS_OPEN_ACCOUNT,
        .facts = raise_facts(spec, fact), .choices = ctx->row->answers.count,
        .proposal = spec->proposal, .can_undo = spec->can_undo, .state = NOTICE_STATE_NOT_KNOWN,
    };
    from_accounts_subject(fact->account, spec->window, fact->group, ctx->raise->subject);
}

static bool verify_raise(const notice_raise *raise, const from_accounts_out *out) {
    notice_texts texts;
    ev_bytes tail = {.bytes = out->bytes + RAISE_FIXED_BYTES, .len = out->bytes_len - RAISE_FIXED_BYTES};
    return notice_raise_holds(raise) && notice_texts_read(raise, tail, &texts);
}

static from_accounts_rc emit_raise(const from_accounts_fact *fact, const raise_spec *spec, from_accounts_out *out) {
    const notice_kind_row *row = notice_kinds_by_number(spec->kind);
    if (row == NULL) return FROM_ACCOUNTS_BAD_KIND;
    notice_raise raise;
    raise_ctx ctx = {.fact = fact, .spec = spec, .row = row, .raise = &raise};
    fill_raise(&ctx);
    from_accounts_rc result = write_tail(&ctx, out);
    if (result != FROM_ACCOUNTS_OK || !verify_raise(&raise, out)) {
        memset(out, 0, sizeof *out);
        return result != FROM_ACCOUNTS_OK ? result : FROM_ACCOUNTS_BAD_TEXT;
    }
    memcpy(out->bytes, &raise, sizeof raise);
    out->event = FROM_ACCOUNTS_EVENT_RAISE;
    out->kind = spec->kind;
    return FROM_ACCOUNTS_OK;
}

static from_accounts_rc make_pace(const from_accounts_fact *fact, from_accounts_out *out) {
    if (!fact->is_longest_window) return FROM_ACCOUNTS_NOT_LONGEST_WINDOW;
    if (fact->state == FROM_ACCOUNTS_PACE_OK) {
        if (fact->over_kind != NOTICE_KIND_LIMIT_USED_TOO_FAST && fact->over_kind != NOTICE_KIND_LIMIT_USED_TOO_SLOWLY) {
            return FROM_ACCOUNTS_BAD_KIND;
        }
        return emit_over(fact, fact->over_kind, FROM_ACCOUNTS_WINDOW_NONE, out);
    }
    if (!time_pair_ok(fact)) return FROM_ACCOUNTS_BAD_TIME;
    bool fast = fact->state == FROM_ACCOUNTS_TOO_FAST;
    raise_spec spec = {
        .kind = fast ? NOTICE_KIND_LIMIT_USED_TOO_FAST : NOTICE_KIND_LIMIT_USED_TOO_SLOWLY,
        .window = FROM_ACCOUNTS_WINDOW_NONE,
        .until_s = fact->until_s,
        .until_known = fact->until_known,
        .proposal = fast && fact->until_known ? 1u : 0u,
        .can_undo = 1u,
    };
    return emit_raise(fact, &spec, out);
}

static from_accounts_rc make_used_up(const from_accounts_fact *fact, from_accounts_out *out) {
    if (fact->state == FROM_ACCOUNTS_BACK) {
        if (!fact->account_answered) return FROM_ACCOUNTS_STILL_WAITING;
        return emit_over(fact, NOTICE_KIND_LIMIT_USED_UP, fact->window, out);
    }
    if (!time_pair_ok(fact)) return FROM_ACCOUNTS_BAD_TIME;
    raise_spec spec = {
        .kind = NOTICE_KIND_LIMIT_USED_UP,
        .window = fact->window,
        .until_s = fact->until_s,
        .until_known = fact->until_known,
        .proposal = 0u,
        .can_undo = 0u,
    };
    return emit_raise(fact, &spec, out);
}

static from_accounts_rc make_empty_early(const from_accounts_fact *fact, from_accounts_out *out) {
    if (fact->empty.verdict == EMPTYRULE_CANNOT_TELL) return FROM_ACCOUNTS_CANNOT_TELL;
    if (fact->empty.verdict == EMPTYRULE_ENOUGH) return emit_over(fact, NOTICE_KIND_LIMIT_EMPTY_EARLY, fact->window, out);
    if (fact->empty.verdict != EMPTYRULE_MAY_BE_EMPTY && fact->empty.verdict != EMPTYRULE_WILL_BE_EMPTY) {
        return FROM_ACCOUNTS_BAD_STATE;
    }
    raise_spec spec = {.kind = NOTICE_KIND_LIMIT_EMPTY_EARLY, .window = fact->window, .can_undo = 1u};
    from_accounts_rc result = empty_reset_s(&fact->empty.reset, &spec.until_known, &spec.until_s);
    if (result != FROM_ACCOUNTS_OK) return result;
    return emit_raise(fact, &spec, out);
}

static from_accounts_rc make_reset_unused(const from_accounts_fact *fact, from_accounts_out *out) {
    if (fact->state == FROM_ACCOUNTS_RESET_GONE) {
        return emit_over(fact, NOTICE_KIND_RESET_UNUSED, fact->window, out);
    }
    if (!time_pair_ok(fact)) return FROM_ACCOUNTS_BAD_TIME;
    if (fact->until_known && fact->now_s != 0) {
        if (fact->now_s >= fact->until_s) return FROM_ACCOUNTS_ALREADY_ENDED;
        if (fact->until_s - fact->now_s > FROM_ACCOUNTS_RESET_WARN_S) return FROM_ACCOUNTS_TOO_EARLY;
    }
    raise_spec spec = {
        .kind = NOTICE_KIND_RESET_UNUSED,
        .window = fact->window,
        .until_s = fact->until_s,
        .until_known = fact->until_known,
        .proposal = 0u,
        .can_undo = 0u,
    };
    return emit_raise(fact, &spec, out);
}

static from_accounts_rc make_money_limit(const from_accounts_fact *fact, from_accounts_out *out) {
    if (fact->state == FROM_ACCOUNTS_MONEY_OPEN) {
        return emit_over(fact, NOTICE_KIND_MONEY_LIMIT_REACHED, FROM_ACCOUNTS_WINDOW_NONE, out);
    }
    if (fact->until_known || fact->until_s != 0) return FROM_ACCOUNTS_BAD_TIME;
    raise_spec spec = {
        .kind = NOTICE_KIND_MONEY_LIMIT_REACHED,
        .window = FROM_ACCOUNTS_WINDOW_NONE,
        .until_s = 0,
        .until_known = false,
        .proposal = 0u,
        .can_undo = 0u,
    };
    return emit_raise(fact, &spec, out);
}

static from_accounts_rc dispatch_non_pace(const from_accounts_fact *fact, from_accounts_out *out) {
    if (fact->state == FROM_ACCOUNTS_USED_UP || fact->state == FROM_ACCOUNTS_BACK) return make_used_up(fact, out);
    if (fact->state == FROM_ACCOUNTS_EMPTY_EARLY) return make_empty_early(fact, out);
    if (fact->state == FROM_ACCOUNTS_RESET_UNUSED || fact->state == FROM_ACCOUNTS_RESET_GONE) return make_reset_unused(fact, out);
    if (fact->state == FROM_ACCOUNTS_MONEY_LIMIT || fact->state == FROM_ACCOUNTS_MONEY_OPEN) return make_money_limit(fact, out);
    return FROM_ACCOUNTS_BAD_STATE;
}

from_accounts_rc from_accounts_make(const from_accounts_fact *fact, from_accounts_out *out) {
    from_accounts_rc result = check_common(fact, out);
    if (out != NULL) memset(out, 0, sizeof *out);
    if (result != FROM_ACCOUNTS_OK) return result;
    if (fact->state == FROM_ACCOUNTS_TOO_FAST || fact->state == FROM_ACCOUNTS_TOO_SLOWLY || fact->state == FROM_ACCOUNTS_PACE_OK) {
        return make_pace(fact, out);
    }
    return dispatch_non_pace(fact, out);
}

#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { HANDLERS = 4, ANSWERED_EMITS = 8, FOLDS = 8, RAW_DAY = 19800, RAW_NOW = 1717000000, SCRATCH = 4096 };

typedef struct emit_row {
    uint16_t kind;
    uint16_t most;
    const ev_entry *entry;
} emit_row;

typedef struct handler_row {
    uint16_t kind;
    uint32_t least;
    const ev_entry *entry;
    uint16_t emits;
} handler_row;

static const emit_row answered_emits[ANSWERED_EMITS] = {
    {OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, VIVA_PARSE_KIND_MOST, &bank_cardpay_put_sale_entry},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, 2, &bank_cardpay_put_taken_up_to_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, VIVA_PARSE_KIND_MOST, &bank_wallet_put_balance_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, VIVA_PARSE_KIND_MOST, &bank_wallet_put_beneficiary_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, VIVA_PARSE_KIND_MOST, &bank_wallet_put_beneficiary_name_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, VIVA_PARSE_KIND_MOST, &bank_wallet_put_txn_entry},
    {VIVA_OUTCALL_RESULT, 1, &outcall_result_entry},
    {VIVA_PARSE_NEXT, 1, &viva_parse_next_entry}};

static const handler_row handlers[HANDLERS] = {
    {VIVA_OUTCALL_ANSWERED, sizeof(outcall_answered), &outcall_answered_entry, ANSWERED_EMITS},
    {VIVA_CLOCK_TICK, sizeof(clock_tick), &clock_tick_entry, 1},
    {EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry, 1},
    {VIVA_PARSE_SLICE, sizeof(viva_parse_slice), &viva_parse_slice_entry, ANSWERED_EMITS}};

static const handler_row folds[FOLDS] = {
    {VIVA_OUTCALL_GO, sizeof(outcall_go), &outcall_go_entry, 0},
    {VIVA_OUTCALL_ANSWERED, sizeof(outcall_answered), &outcall_answered_entry, 0},
    {VIVA_OUTCALL_DONE, sizeof(outcall_done), &outcall_done_entry, 0},
    {VIVA_PARSE_NEXT, sizeof(viva_parse_next), &viva_parse_next_entry, 0},
    {VIVA_OUTCALL_RESULT, sizeof(outcall_result), &outcall_result_entry, 0},
    {VIVA_PULL_AGAIN, sizeof(viva_pull_again), &viva_pull_again_entry, 0},
    {EV_KIND_STARTED, sizeof(ev_started), &ev_rt_started_entry, 0},
    {VIVA_PARSE_SLICE, sizeof(viva_parse_slice), &viva_parse_slice_entry, 0}};

static void check_emits(const ev_handler *handler, uint32_t which) {
    static const emit_row tick_emit = {VIVA_PARSE_SLICE, 1, &viva_parse_slice_entry};
    static const emit_row refused_emit = {VIVA_PULL_AGAIN, 1, &viva_pull_again_entry};
    const emit_row *rows = which == 1u ? &tick_emit : which == 2u ? &refused_emit : answered_emits;
    for (uint32_t index = 0; index < handlers[which].emits; index++) {
        viva_parse_fuzz_require(handler->emits[index].kind == rows[index].kind);
        viva_parse_fuzz_require(handler->emits[index].most == rows[index].most);
        viva_parse_fuzz_require(handler->emits[index].entry == rows[index].entry);
    }
}

static void check_handlers(void) {
    viva_parse_fuzz_require(viva_parse_module.handler_count == HANDLERS);
    for (uint32_t index = 0; index < HANDLERS; index++) {
        const ev_handler *handler = &viva_parse_module.handlers[index];
        viva_parse_fuzz_require(handler->kind == handlers[index].kind && handler->least == handlers[index].least);
        viva_parse_fuzz_require(handler->entry == handlers[index].entry && handler->handle != NULL);
        viva_parse_fuzz_require(handler->emit_count == handlers[index].emits);
        check_emits(handler, index);
    }
}

static void check_selectors(void) {
    const ev_selector *walk = &viva_parse_module.selectors[0];
    const ev_selector *config = &viva_parse_module.selectors[1];
    viva_parse_fuzz_require(viva_parse_module.selector_count == 2u && walk->fold_count == FOLDS);
    viva_parse_fuzz_require(strcmp(walk->name, "viva.walk") == 0 && strcmp(config->name, "viva.config") == 0);
    viva_parse_fuzz_require(walk->offset == offsetof(viva_parse_state, walk) && walk->bytes == sizeof(viva_parse_walk));
    viva_parse_fuzz_require(config->offset == offsetof(viva_parse_state, config));
    viva_parse_fuzz_require(config->bytes == sizeof(viva_parse_config) && config->fold_count == 0);
    for (uint32_t index = 0; index < FOLDS; index++) {
        viva_parse_fuzz_require(walk->folds[index].kind == folds[index].kind && walk->folds[index].fold != NULL);
        viva_parse_fuzz_require(walk->folds[index].least == folds[index].least);
        viva_parse_fuzz_require(walk->folds[index].entry == folds[index].entry);
    }
}

void viva_fuzz_meta_check(void) {
    const ev_read *reads = viva_parse_module.reads;
    viva_parse_fuzz_require(strcmp(viva_parse_module.name, "viva.parse") == 0);
    viva_parse_fuzz_require(viva_parse_module.read_count == 2u && viva_parse_module.state_bytes == sizeof(viva_parse_state));
    viva_parse_fuzz_require(strcmp(reads[0].selector, "viva.walk") == 0 && reads[0].bytes == sizeof(viva_parse_walk));
    viva_parse_fuzz_require(strcmp(reads[1].selector, "viva.config") == 0 && reads[1].bytes == sizeof(viva_parse_config));
    viva_parse_fuzz_require(viva_parse_module.scratch_bytes <= VIVA_PARSE_SCRATCH_BYTES);
    check_handlers();
    check_selectors();
}

static bool json_valid(core_str_t body) {
    static char scratch[SCRATCH];
    jpull_t pull;
    jpull_tok_t token;
    jpull_limits_t limits = jpull_limits_default();
    jpull_kind_t kind = JP_ERROR;
    limits.max_depth = 16;
    limits.skip_overlong = true;
    if (!jpull_init(&pull, scratch, sizeof scratch, &limits) || !jpull_feed(&pull, body, true)) return false;
    for (uint32_t turn = 0; turn <= body.len + 2u; turn++) {
        kind = jpull_next(&pull, &token);
        if (kind == JP_END || kind == JP_ERROR || kind == JP_NEED_MORE) break;
    }
    return kind == JP_END;
}

static void raw_go(uint16_t operation) {
    outcall_go sent;
    viva_arg arg;
    memset(&sent, 0, sizeof sent);
    memset(&arg, 0, sizeof arg);
    arg.now_utc = RAW_NOW;
    arg.page = 1;
    sent.call = BENCH_CALL;
    sent.operation = operation;
    memcpy(sent.arg, &arg, sizeof arg);
    host_reset();
    host_config()->start_set = 1;
    host_config()->start_day = RAW_DAY;
    host_fold(VIVA_OUTCALL_GO, &sent, sizeof sent);
}

void viva_fuzz_raw_case(const uint8_t *data, size_t size) {
    static _Alignas(8) unsigned char room[OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX];
    outcall_answered answered;
    core_str_t body = {(const char *)data + 1, size - 1u};
    const outcall_result *result;
    if (size < 1u || body.len > OUTCALL_ANSWERED_TAIL_MAX) return;
    raw_go((uint16_t)(1u + data[0] % 4u));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = 1;
    answered.status = VIVA_PARSE_HTTP_OK;
    answered.exchanged = 1;
    answered.body_bytes = (uint32_t)body.len;
    memcpy(room, &answered, sizeof answered);
    memcpy(room + sizeof answered, body.ptr, body.len);
    host_deliver(VIVA_OUTCALL_ANSWERED, room, (uint32_t)(sizeof answered + body.len), (uint32_t)body.len);
    viva_parse_fuzz_require(host_outputs() > 0 && host_output_at(host_outputs() - 1u)->head.kind == VIVA_OUTCALL_RESULT);
    if (json_valid(body)) return;
    result = (const outcall_result *)(const void *)host_output_at(0)->payload;
    viva_parse_fuzz_require(host_outputs() == 1u && result->outcome == OUTCALL_OUTCOME_BAD_ANSWER);
    viva_parse_fuzz_require(result->done_arg[offsetof(viva_done, answer)] == VIVA_ANSWER_MALFORMED);
}

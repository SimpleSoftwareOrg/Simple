#include "lib/edge/runmeter/tests/runmeter_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

runmeter runmeter_kit_meter;

const runmeter_price runmeter_kit_prices[RUNMETER_KIT_PRICES] = {
    {{"model-g", 7}, 0, {3000000, 300000, 3750000, 15000000}, 15},
    {{"model-g", 7}, 200000, {6000000, 600000, 7500000, 22500000}, 15},
    {{"model-c", 7}, 0, {3000000, 300000, 3750000, 15000000}, 13},
    {{"model-free", 10}, 0, {0, 0, 0, 0}, 15},
};

const runmeter_kit_use runmeter_kit_sample_use = {"70", "500", "0", "90", "25"};
const runmeter_kit_use runmeter_kit_one_fresh = {"1", "0", "0", "0", "0"};

static void put_cstr(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_field(core_buf_t *into, const char *key, const char *value, bool *first) {
    if (value == NULL) return;
    if (!*first) put_cstr(into, ",");
    *first = false;
    put_cstr(into, "\"");
    put_cstr(into, key);
    put_cstr(into, "\":");
    put_cstr(into, value);
}

static void put_agy_usage(core_buf_t *into, const runmeter_kit_use *use) {
    bool first = true;
    put_cstr(into, ",\"usage\":{");
    put_field(into, "input_tokens", use->fresh, &first);
    put_field(into, "cache_read_tokens", use->cache_read, &first);
    put_field(into, "output_tokens", use->out, &first);
    put_field(into, "thinking_tokens", use->think, &first);
    put_cstr(into, "}");
}

void runmeter_kit_agy_init(core_buf_t *into, const char *model) {
    put_cstr(into, "{\"event\":\"init\",\"conversation_id\":\"talk-1\",\"init\":{\"model\":\"");
    put_cstr(into, model);
    put_cstr(into, "\"}}\n");
}

void runmeter_kit_agy_step(core_buf_t *into, const char *step, const char *state, const runmeter_kit_use *use) {
    put_cstr(into, "{\"event\":\"step_update\",\"step_update\":{\"step_index\":");
    put_cstr(into, step);
    put_cstr(into, ",\"state\":\"");
    put_cstr(into, state);
    put_cstr(into, "\"");
    if (use != NULL) put_agy_usage(into, use);
    put_cstr(into, "}}\n");
}

void runmeter_kit_agy_result(core_buf_t *into, const runmeter_kit_use *use) {
    put_cstr(into, "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\"");
    if (use != NULL) put_agy_usage(into, use);
    put_cstr(into, "}}\n");
}

void runmeter_kit_opencode_start(core_buf_t *into) {
    put_cstr(into, "{\"type\":\"step_start\",\"sessionID\":\"ses_1\",\"part\":{\"type\":\"step-start\"}}\n");
}

static void put_opencode_tokens(core_buf_t *into, const runmeter_kit_use *use, bool *first) {
    bool inner = true;
    bool cache = true;
    if (use == NULL) return;
    if (!*first) put_cstr(into, ",");
    *first = false;
    put_cstr(into, "\"tokens\":{");
    put_field(into, "input", use->fresh, &inner);
    put_field(into, "output", use->out, &inner);
    put_field(into, "reasoning", use->think, &inner);
    if (use->cache_read != NULL || use->cache_write != NULL) {
        put_cstr(into, inner ? "\"cache\":{" : ",\"cache\":{");
        put_field(into, "read", use->cache_read, &cache);
        put_field(into, "write", use->cache_write, &cache);
        put_cstr(into, "}");
    }
    put_cstr(into, "}");
}

void runmeter_kit_opencode_finish(core_buf_t *into, const char *cost, const runmeter_kit_use *use) {
    bool first = true;
    put_cstr(into, "{\"type\":\"step_finish\",\"sessionID\":\"ses_1\",\"part\":{");
    put_field(into, "cost", cost, &first);
    put_opencode_tokens(into, use, &first);
    put_cstr(into, "}}\n");
}

void runmeter_kit_claude_system(core_buf_t *into) {
    put_cstr(into, "{\"type\":\"system\",\"subtype\":\"init\",\"session_id\":\"s-1\"}\n");
}

void runmeter_kit_claude_assistant(core_buf_t *into) {
    put_cstr(into, "{\"type\":\"assistant\",\"message\":{\"usage\":{\"input_tokens\":10,\"output_tokens\":20}}}\n");
}

void runmeter_kit_claude_result(core_buf_t *into, const char *total) {
    put_cstr(into, "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false");
    if (total != NULL) {
        put_cstr(into, ",\"total_cost_usd\":");
        put_cstr(into, total);
    }
    put_cstr(into, "}\n");
}

runmeter_run runmeter_kit_run(uint32_t row_index, const char *model, bool priced, runmeter_past past) {
    return (runmeter_run){
        .row = agentrow_at(row_index),
        .model = core_str_from_cstr(model),
        .prices = priced ? runmeter_kit_prices : NULL,
        .price_count = priced ? RUNMETER_KIT_PRICES : 0u,
        .past = past,
    };
}

void runmeter_kit_write_amount(core_buf_t *said, const runmeter_amount *amount) {
    if (amount->answer == (uint64_t)INT64_MAX) {
        put_cstr(said, "whole ");
    } else {
        core_buf_put_u64(said, amount->answer);
        put_cstr(said, " ");
    }
    core_buf_put_u64(said, amount->amount);
    put_cstr(said, amount->basis == RUNMETER_TOLD ? " told\n" : " worked-out\n");
}

bool runmeter_kit_feed(core_buf_t *said, core_str_t text, size_t piece) {
    runmeter_amount amount;
    for (size_t used = 0; used < text.len; used += piece) {
        size_t left = text.len - used;
        core_str_t rest = {text.ptr + used, left < piece ? left : piece};
        while (runmeter_feed(&runmeter_kit_meter, &rest, &amount)) {
            runmeter_kit_write_amount(said, &amount);
        }
        if (rest.len != 0u) return false;
    }
    return !core_buf_overflow(said);
}

bool runmeter_kit_read(core_buf_t *said, const runmeter_run *run, core_str_t text, size_t piece) {
    runmeter_amount amount;
    runmeter_end ended;
    if (!runmeter_begin(&runmeter_kit_meter, run) || !runmeter_kit_feed(said, text, piece)) return false;
    for (ended = runmeter_finish(&runmeter_kit_meter, &amount); ended == RUNMETER_ANSWER;
         ended = runmeter_finish(&runmeter_kit_meter, &amount)) {
        runmeter_kit_write_amount(said, &amount);
    }
    if (ended == RUNMETER_WHOLE) {
        runmeter_kit_write_amount(said, &amount);
        put_cstr(said, "seat ended\n");
    } else if (ended == RUNMETER_NO_WHOLE) {
        put_cstr(said, "no whole\nseat ended\n");
    }
    return !core_buf_overflow(said);
}

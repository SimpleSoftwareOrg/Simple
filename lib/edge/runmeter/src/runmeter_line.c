#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/edge/runmeter/src/runmeter_inner.h"
#include "lib/fmt/jnum/jnum.h"

typedef enum { STEP_NEW = 0, STEP_OLD, STEP_ODD } step_kind;

static bool text_is(const runmeter_value *value, const char *word) {
    core_str_t text = {value->bytes, value->len};
    return value->kind == RUNMETER_TEXT && core_str_eq(text, core_str_from_cstr(word));
}

static void keep_model(runmeter *meter) {
    const runmeter_value *value = &meter->values[RUNMETER_AT_MODEL];
    if (value->kind == RUNMETER_ABSENT) return;
    if (value->kind != RUNMETER_TEXT) {
        meter->model_len = 0;
        return;
    }
    meter->model_len = value->len;
    if (value->len > 0u) memcpy(meter->model, value->bytes, value->len);
}

static void keep_total(runmeter *meter) {
    const runmeter_value *value = &meter->values[RUNMETER_AT_TOTAL];
    uint64_t dollars = 0;
    if (meter->form->total_type == NULL || !text_is(&meter->values[RUNMETER_AT_TYPE], meter->form->total_type)) return;
    if (value->kind != RUNMETER_NUMBER || !runmeter_dollars((core_str_t){value->bytes, value->len}, &dollars)) return;
    if (dollars > meter->run.past.told) meter->total = dollars;
}

static bool is_answer(const runmeter *meter) {
    if (meter->form->answer_type == NULL || !text_is(&meter->values[RUNMETER_AT_TYPE], meter->form->answer_type)) return false;
    if (meter->form->answer_state != NULL && !text_is(&meter->values[RUNMETER_AT_STATE], meter->form->answer_state)) return false;
    return meter->values[RUNMETER_AT_FRESH].kind != RUNMETER_ABSENT || meter->values[RUNMETER_AT_OUT].kind != RUNMETER_ABSENT ||
           meter->values[RUNMETER_AT_COST].kind != RUNMETER_ABSENT;
}

static step_kind step_of(runmeter *meter) {
    const runmeter_value *value = &meter->values[RUNMETER_AT_STEP];
    uint64_t step = 0;
    if (meter->form->paths[RUNMETER_AT_STEP] == NULL) return STEP_NEW;
    if (value->kind != RUNMETER_NUMBER || !jnum_to_u64((core_str_t){value->bytes, value->len}, &step) || step >= (uint64_t)INT64_MAX) {
        return STEP_ODD;
    }
    if (step < meter->steps) return STEP_OLD;
    meter->steps = step + 1u;
    return STEP_NEW;
}

static bool cost_told(runmeter *meter, runmeter_amount *amount) {
    const runmeter_value *value = &meter->values[RUNMETER_AT_COST];
    uint64_t dollars = 0;
    if (value->kind != RUNMETER_NUMBER || !runmeter_dollars((core_str_t){value->bytes, value->len}, &dollars) || dollars == 0) {
        return false;
    }
    if (meter->told_sum < (uint64_t)INT64_MAX && dollars < (uint64_t)INT64_MAX - meter->told_sum) {
        meter->told_sum += dollars;
    } else {
        meter->all_told = false;
    }
    amount->amount = dollars;
    amount->basis = RUNMETER_TOLD;
    return true;
}

static bool token_read(const runmeter *meter, runmeter_place place, uint64_t *count) {
    const runmeter_value *value = &meter->values[place];
    if (meter->form->paths[place] == NULL) {
        *count = 0;
        return true;
    }
    return value->kind == RUNMETER_NUMBER && jnum_to_u64((core_str_t){value->bytes, value->len}, count);
}

static bool tokens_of(const runmeter *meter, uint64_t *tokens) {
    uint64_t think = 0;
    bool read = token_read(meter, RUNMETER_AT_FRESH, &tokens[RUNMETER_FRESH]) &&
                token_read(meter, RUNMETER_AT_CACHE_READ, &tokens[RUNMETER_CACHE_READ]) &&
                token_read(meter, RUNMETER_AT_CACHE_WRITE, &tokens[RUNMETER_CACHE_WRITE]) &&
                token_read(meter, RUNMETER_AT_OUT, &tokens[RUNMETER_OUT]) && token_read(meter, RUNMETER_AT_THINK, &think);
    if (!read || think > UINT64_MAX - tokens[RUNMETER_OUT]) return false;
    tokens[RUNMETER_OUT] += think;
    return true;
}

static bool amount_of(runmeter *meter, runmeter_amount *amount) {
    uint64_t tokens[RUNMETER_KINDS] = {0};
    uint64_t millionths = 0;
    if (cost_told(meter, amount)) return true;
    meter->all_told = false;
    if (!tokens_of(meter, tokens) || !runmeter_priced(meter, tokens, &millionths)) return false;
    amount->amount = millionths;
    amount->basis = RUNMETER_WORKED_OUT;
    return true;
}

bool runmeter_line(runmeter *meter, runmeter_amount *amount) {
    step_kind step;
    bool known;
    keep_model(meter);
    keep_total(meter);
    if (!is_answer(meter)) return false;
    step = step_of(meter);
    if (step == STEP_OLD) return false;
    known = step == STEP_NEW && amount_of(meter, amount);
    meter->unknown += known ? 0u : 1u;
    if (!known) return false;
    meter->answers++;
    amount->answer = meter->answers;
    return true;
}

bool runmeter_whole(const runmeter *meter, runmeter_amount *amount) {
    uint64_t whole = 0;
    if (meter->form->total_type != NULL) {
        whole = meter->total - meter->run.past.told;
    } else if (meter->all_told && meter->unknown == 0u && meter->broken == 0u) {
        whole = meter->told_sum;
    }
    if (whole == 0u) return false;
    *amount = (runmeter_amount){(uint64_t)INT64_MAX, whole, RUNMETER_TOLD};
    return true;
}

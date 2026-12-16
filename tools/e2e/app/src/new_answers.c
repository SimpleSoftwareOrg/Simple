#include <string.h>

#include "lib/drv/https/https.h"
#include "tools/e2e/app/src/new_internal.h"

enum { KEYS_STATUS = 200 };

static const char keys_service[] = "signin";
static const char keys_operation[] = "keys";
static const char no_body[] = "-";

static uint32_t keys_rule(e2e_runner *runner, core_str_t body, uint32_t status, uint32_t times) {
    hostsim_answer answer = {.host = new_issuer_host(), .path = new_keys_path(), .body = body, .status = (uint16_t)status,
                             .outcome = HTTPS_ANSWERED, .exchanged = 1, .times = times};
    return hostsim_rule_add(&runner->sim, &answer);
}

e2e_rc new_serve_keys(e2e_runner *runner) {
    runner->sim.rule_count = 0;
    for (uint32_t index = 0; index < runner->answer_count; index++) {
        e2e_answer *answer = &runner->answers[index];
        answer->rule = keys_rule(runner, (core_str_t){answer->body, answer->len}, answer->status, 1);
        if (answer->rule == 0) {
            return E2E_E_FULL;
        }
    }
    runner->keys_rule = keys_rule(runner, hostsim_jwks(), KEYS_STATUS, 0);
    return runner->keys_rule == 0 ? E2E_E_FULL : E2E_OK;
}

static void forget_answer(e2e_runner *runner, uint32_t index) {
    uint32_t after = runner->answer_count - index - 1u;
    if (after > 0) {
        memmove(&runner->answers[index], &runner->answers[index + 1u], after * sizeof runner->answers[0]);
    }
    runner->answer_count--;
}

void new_count_answers(e2e_runner *runner) {
    uint32_t index = 0;
    while (index < runner->answer_count) {
        if (hostsim_rule_used(&runner->sim, runner->answers[index].rule) == 0) {
            index++;
            continue;
        }
        runner->counts.scripted++;
        forget_answer(runner, index);
    }
}

static bool answers_key_fetch(const case_file *file, const case_answer *answer) {
    return core_str_eq(case_text(file, answer->service), core_str_from_cstr(keys_service)) &&
           core_str_eq(case_text(file, answer->operation), core_str_from_cstr(keys_operation));
}

static e2e_rc read_body(e2e_runner *runner, core_str_t path, e2e_answer *answer) {
    core_buf_t into;
    answer->len = 0;
    if (core_str_eq(path, core_str_from_cstr(no_body))) {
        return E2E_OK;
    }
    if (runner->bodies.read == NULL || !core_buf_init(&into, answer->body, sizeof answer->body) ||
        !runner->bodies.read(runner->bodies.context, path, &into) || core_buf_overflow(&into)) {
        return E2E_E_BODY;
    }
    answer->len = (uint32_t)core_buf_len(&into);
    return E2E_OK;
}

e2e_rc new_queue_answer(e2e_runner *runner, const case_step *step) {
    e2e_answer *answer;
    e2e_rc result;
    if (!answers_key_fetch(runner->file, &step->answer)) {
        runner->counts.kept++;
        return E2E_OK;
    }
    if (runner->answer_count >= E2E_ANSWERS) {
        return E2E_E_FULL;
    }
    answer = &runner->answers[runner->answer_count];
    answer->status = step->answer.status;
    result = read_body(runner, case_text(runner->file, step->answer.body), answer);
    if (result != E2E_OK) {
        return result;
    }
    runner->answer_count++;
    return new_serve_keys(runner);
}

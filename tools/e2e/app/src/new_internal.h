#ifndef TOOLS_E2E_APP_SRC_NEW_INTERNAL_H
#define TOOLS_E2E_APP_SRC_NEW_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/e2e/app/e2e_app.h"

typedef enum { NEW_ASK_CALL = 1, NEW_ASK_TOOLS_LIST = 2, NEW_ASK_INITIALIZE = 3 } new_ask_kind;

typedef struct new_ask {
    new_ask_kind kind;
    uint8_t credential;
    core_str_t who;
    core_str_t name;
    core_str_t arguments;
} new_ask;

bool new_token(core_str_t name, core_str_t *token);
core_str_t new_issuer_host(void);
core_str_t new_keys_path(void);

e2e_rc new_start(e2e_runner *runner, int64_t now);
e2e_rc new_start_on(e2e_runner *runner, const root_config *root, int64_t now);
e2e_rc new_restart(e2e_runner *runner);
e2e_rc new_stop(e2e_runner *runner);
e2e_rc new_move_clock(e2e_runner *runner, int64_t now);
e2e_rc new_settle_chasing(e2e_runner *runner);
e2e_rc new_settle(e2e_runner *runner);
e2e_rc new_ticks(e2e_runner *runner, uint32_t ticks);

e2e_rc new_queue_answer(e2e_runner *runner, const case_step *step);
e2e_rc new_serve_keys(e2e_runner *runner);
void new_outside_clear(e2e_runner *runner);
const char *new_outside_credentials(e2e_runner *runner);
bool new_outside_answer(e2e_runner *runner, const case_step *step, uint32_t step_index);
const hostsim_serve_ops *new_outside_server(void);
bool new_outside_blobs_fit(const e2e_runner *runner, const root_config *root);
hostsim_place new_outside_blobs(const e2e_runner *runner, const root_config *root);
void new_crash_clear(e2e_runner *runner);
void new_crash_arm_now(e2e_runner *runner);
void new_crash_served(e2e_runner *runner, const e2e_outside_call *call);
void new_crash_before_stop(e2e_runner *runner);
void new_count_answers(e2e_runner *runner);

e2e_rc new_ask_server(e2e_runner *runner, const new_ask *ask, bool *is_error);
bool new_resolve_tool(core_str_t tool, core_str_t *family, core_str_t *action);
bool new_with_action(core_str_t action, core_str_t arguments, core_buf_t *out);

#endif

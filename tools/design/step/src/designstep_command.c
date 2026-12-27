#include "lib/io/posix_fs/own_file.h"
#include "tools/design/step/src/designstep_internal.h"

static const char usage_text[] = "usage: designstep CHECK IN OUT\n";
static const char bad_check_text[] = "designstep: not a check of this version\n";
static const char too_large_text[] = "designstep: output buffer is too small for the report\n";

static int fail_with(designstep_call *call, const char *text) {
    call->text = core_str_from_cstr(text);
    call->to_errors = true;
    return 2;
}

static int fail_state(designstep_call *call, designstep_state *state, core_buf_t *into) {
    (void)core_buf_init(into, call->out, call->out_bytes);
    if (!designstep_write_error(&state->error, into)) return fail_with(call, too_large_text);
    call->text = core_buf_str(into);
    call->to_errors = true;
    return 2;
}

static int fail_drop(designstep_call *call, designstep_state *state, const posix_fs_sys_t *sys, core_buf_t *into) {
    designstep_drop_out_with(call->words[3], sys, state);
    return fail_state(call, state, into);
}

static int write_report(designstep_call *call, designstep_state *state, const posix_fs_sys_t *sys, core_buf_t *into) {
    if (!core_buf_init(into, call->out, call->out_bytes)) {
        designstep_drop_out_with(call->words[3], sys, state);
        return fail_with(call, too_large_text);
    }
    checkreport_reason reason = checkreport_write(&state->report, into);
    if (reason != CHECKREPORT_FINE) {
        designstep_set_error(&state->error, (designstep_where){call->words[3], 0u}, "report_failed", "cannot encode report");
        return fail_drop(call, state, sys, into);
    }
    if (designstep_write_out_with(call->words[3], core_buf_str(into), sys, state) != 0) {
        return fail_state(call, state, into);
    }
    call->text = (core_str_t){"", 0u};
    call->to_errors = false;
    return 0;
}

int designstep_command(designstep_call *call, designstep_state *state) {
    if (call == NULL || state == NULL) return 2;
    designstep_reset(state);
    if (call->count != 4) return fail_with(call, usage_text);
    posix_fs_sys_t own = posix_fs_own_sys();
    const posix_fs_sys_t *sys = call->sys != NULL ? call->sys : &own;
    designstep_check check = designstep_parse_check(call->words[1]);
    if (check == DESIGNSTEP_CHECK_UNKNOWN) {
        designstep_drop_out_with(call->words[3], sys, state);
        return fail_with(call, bad_check_text);
    }
    core_buf_t into;
    if (designstep_run_folder(check, call->words[2], state) != 0) return fail_drop(call, state, sys, &into);
    return write_report(call, state, sys, &into);
}

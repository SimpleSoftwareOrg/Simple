#include "tools/quietpush/quietpush.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lib/io/posix_clock/posix_clock.h"
enum { QP_POLL_MS = 5, QP_REAP_TURNS = 1000, QP_MS_PER_S = 1000, QP_US_PER_MS = 1000 };
bool qp_words_fill(qp_words *words, const char *const *items) {
    words->used = 0; words->count = 0;
    while (items[words->count] != NULL) {
        size_t len = strlen(items[words->count]) + 1;
        if (words->count + 1 >= QP_WORDS_MOST || len > sizeof words->text - words->used) return false;
        words->list[words->count] = words->text + words->used;
        memcpy(words->list[words->count], items[words->count], len);
        words->used += len; words->count += 1;
    }
    words->list[words->count] = NULL;
    return true;
}
void qp_find_bin(const char *name, const char *fallback, char out[QP_PATH_BYTES]) {
    core_str_t rest = core_str_from_cstr(getenv("PATH"));
    while (rest.len > 0) {
        core_str_t part;
        core_str_halve(rest, core_str_from_cstr(":"), &part, &rest);
        if (part.len == 0) continue;
        int32_t len = snprintf(out, QP_PATH_BYTES, "%.*s/%s", (int32_t)part.len, part.ptr, name);
        if (len > 0 && len < QP_PATH_BYTES && access(out, X_OK) == 0) return;
    }
    int32_t flen = snprintf(out, QP_PATH_BYTES, "%s", fallback);
    if (flen <= 0 || flen >= QP_PATH_BYTES) { out[0] = '\0'; (void)fprintf(stderr, "quietpush: binary path is too long\n"); }
}
static uint64_t mono_ms(void *clock_ctx) { return posix_clock_now_us((posix_clock_t *)clock_ctx) / QP_US_PER_MS; }
static void drain_out(pproc_t *proc, pproc_stream_t stream, qp_child_req *req) {
    uint8_t sink[128]; size_t got = 0;
    for (;;) {
        bool keep = stream == PPROC_STDOUT && req->output_len < req->output_cap;
        uint8_t *dst = keep ? req->output + req->output_len : sink;
        size_t cap = keep ? req->output_cap - req->output_len : sizeof sink;
        if (pproc_read(proc, stream, (pproc_buffer_t){dst, cap}, &got) != PPROC_OK || got == 0) return;
        if (keep) req->output_len += got;
    }
}
static void feed_input(pproc_t *proc, const qp_child_req *req, size_t *sent, bool *ended) {
    size_t wrote = 0;
    if (*ended) return;
    if (*sent >= req->input_len) { (void)pproc_end_input(proc); *ended = true; return; }
    pproc_rc_t status = pproc_write(proc, (pproc_piece_t){req->input + *sent, req->input_len - *sent}, &wrote);
    if (status == PPROC_OK) *sent += wrote;
    else if (status == PPROC_ERR) *ended = true;
}
static bool pump_child(pproc_t *proc, qp_child_req *req, qp_clock_fn now_ms, void *clock_ctx) {
    uint64_t limit_ms = now_ms(clock_ctx) + (uint64_t)req->timeout_s * QP_MS_PER_S;
    size_t sent = 0;
    bool ended = false;
    pproc_exit_t info = {0};
    pproc_rc_t status;
    while ((status = pproc_poll_exit(proc, &info)) == PPROC_AGAIN) {
        feed_input(proc, req, &sent, &ended);
        drain_out(proc, PPROC_STDOUT, req);
        drain_out(proc, PPROC_STDERR, req);
        if (now_ms(clock_ctx) >= limit_ms) { req->timed_out = true; return false; }
        (void)poll(NULL, 0, QP_POLL_MS);
    }
    if (status != PPROC_OK) return false;
    drain_out(proc, PPROC_STDOUT, req);
    req->exit_code = info.signal_number != 0 ? -1 : info.status;
    return true;
}
static bool wait_child(pproc_t *proc, bool starting) {
    pproc_exit_t info = {0};
    uint32_t turn;
    for (turn = 0; turn < QP_REAP_TURNS; turn += 1) {
        pproc_rc_t status = starting ? pproc_start_poll(proc) : pproc_poll_exit(proc, &info);
        if (status != PPROC_AGAIN) return status == PPROC_OK;
        (void)poll(NULL, 0, QP_POLL_MS);
    }
    return false;
}
static void close_proc_fds(pproc_t *proc) {
    int32_t *fds[4] = {&proc->out_fd, &proc->err_fd, &proc->error_fd, &proc->in_fd};
    if (proc->sys == NULL) return;
    for (size_t idx = 0; idx < 4; idx += 1) { if (*fds[idx] >= 0) { (void)proc->sys->close(proc->sys_ctx, *fds[idx]); *fds[idx] = -1; } }
    if (proc->pidfd >= 0) { (void)proc->sys->close(proc->sys_ctx, proc->pidfd); proc->pidfd = -1; }
}
static void reap_child(pproc_t *proc, bool done, uint64_t now_ms) {
    if (!done) {
        pproc_kill_now(proc, now_ms);
        bool lost = proc->pid >= 0 && !proc->exit_recorded && proc->error_number != 0;
        if (lost && proc->sys->kill(proc->sys_ctx, -proc->pid, SIGKILL) < 0) (void)proc->sys->kill(proc->sys_ctx, proc->pid, SIGKILL);
        (void)wait_child(proc, false);
    }
    pproc_drop(proc); close_proc_fds(proc);
}
bool qp_drive_child(pproc_t *proc, qp_child_req *req, qp_clock_fn now_ms, void *clock_ctx) {
    bool done = wait_child(proc, true) && pump_child(proc, req, now_ms, clock_ctx);
    reap_child(proc, done, now_ms(clock_ctx)); return done;
}
bool qp_run_child(pproc_t *proc, qp_child_req *req) {
    posix_clock_t clock;
    char env_item[] = "LC_ALL=C", *env_list[] = {env_item, NULL};
    int32_t cwd_fd = open(".", O_RDONLY);
    pproc_start_t spec = {.program = req->program, .argv = req->argv, .environment = env_list, .cwd_fd = cwd_fd};
    req->output_len = 0; req->timed_out = false; req->exit_code = -1;
    bool started = cwd_fd >= 0 && posix_clock_init_real(&clock) && pproc_init_real(proc) && pproc_start_with_input(proc, &spec) == PPROC_OK;
    bool done = started && qp_drive_child(proc, req, mono_ms, &clock);
    if (cwd_fd >= 0) (void)close(cwd_fd);
    return done;
}
static int32_t run_words(qp_state *state, const char *const *items, qp_child_req *req, size_t min_out) {
    if (!qp_words_fill(&state->words, items)) return -1;
    req->program = items[0]; req->argv = state->words.list;
    if (!qp_run_child(&state->proc, req)) return req->timed_out ? -2 : -1;
    return (req->exit_code == 0 && req->output_len >= min_out) ? (int32_t)req->output_len : -1;
}
int32_t qp_openssl_sign(qp_state *state, const qp_run_cfg *cfg, core_str_t key_path, core_str_t text) {
    const char *const items[] = {cfg->openssl_bin, "dgst", "-sha256", "-sign", key_path.ptr, NULL};
    qp_child_req req = {.input = (const uint8_t *)text.ptr, .input_len = text.len,
                        .output_cap = sizeof state->der_buf, .output = state->der_buf, .timeout_s = QP_ANSWER_SECONDS};
    return run_words(state, items, &req, 0);
}
int32_t qp_openssl_pubkey(qp_state *state, const qp_run_cfg *cfg, core_str_t key_path) {
    const char *const items[] = {cfg->openssl_bin, "pkey", "-in", key_path.ptr, "-pubout", "-outform", "DER", NULL};
    qp_child_req req = {.output_cap = sizeof state->pub_buf, .output = state->pub_buf, .timeout_s = QP_ANSWER_SECONDS};
    return run_words(state, items, &req, QP_POINT_BYTES);
}
int32_t qp_curl_post(qp_state *state, const qp_run_cfg *cfg, const qp_url *url, core_str_t auth_val) {
    core_buf_t cfg_buf;
    core_buf_start(&cfg_buf, state->cfg_buf, sizeof state->cfg_buf);
    if (!qp_build_curl_cfg(url, auth_val, &cfg_buf)) return -1;
    const char *const items[] = {cfg->curl_bin, "-q", "--noproxy", "*", "--proto", url->is_test ? "=http" : "=https", "-g", "-s", "-o", "/dev/null",
                                 "-w", "%{http_code}", "-X", "POST", "--connect-timeout", "15", "-m", "30", "--config", "-", NULL};
    char out_buf[16];
    qp_child_req req = {.input = (const uint8_t *)cfg_buf.data, .input_len = core_buf_len(&cfg_buf), .output_cap = sizeof out_buf,
                        .output = (uint8_t *)out_buf, .timeout_s = QP_PHONE_SECONDS};
    int64_t code = 0; int32_t len = run_words(state, items, &req, 0);
    if (len < 0) return len;
    return (qp_parse_number((core_str_t){out_buf, (size_t)len}, &code) && code >= 100) ? (int32_t)code : -1;
}

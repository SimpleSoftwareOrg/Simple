#ifndef TOOLS_QUIETPUSH_QUIETPUSH_H
#define TOOLS_QUIETPUSH_QUIETPUSH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/linematch/linematch.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_proc/posix_proc.h"
enum {
    QP_DONE = 0, QP_FAILED = 1, QP_USAGE = 2, QP_LOCKED = 3,
    QP_LEAST_SECONDS = 600, QP_TOKEN_SECONDS = 21600, QP_KEEP_SECONDS = 3600,
    QP_ANSWER_SECONDS = 15, QP_PHONE_SECONDS = 30, QP_POINT_BYTES = 65,
    QP_HALF_BYTES = 32, QP_SIG_BYTES = 64, QP_PHONES_MOST = 8, QP_RULES_MOST = 16,
    QP_PATH_BYTES = 1024, QP_TEXT_BYTES = 1024, QP_URL_BYTES = 2048, QP_CFG_BYTES = 8192,
    QP_LOG_CHUNK = 4096, QP_LINE_BYTES = 1048576, QP_WORK_BYTES = 8192, QP_STATUS_BYTES = 1024, QP_MAX_REASONS = 16,
    QP_REASON_BYTES = 96, QP_NUM_TEXT_BYTES = 20, QP_STAMP_BYTES = 21, QP_JSON_ARENA_BYTES = 8192,
    QP_WORDS_MOST = 24, QP_WORDS_BYTES = 4096
};
typedef struct qp_url {
    core_str_t scheme, host, netloc, target;
    char scheme_buf[8];
    bool is_test;
    uint16_t port;
} qp_url;
typedef struct qp_rule_list { linematch_program rules[QP_RULES_MOST]; uint32_t count; } qp_rule_list;
typedef struct qp_settings {
    char home[QP_PATH_BYTES], file[QP_PATH_BYTES], contact[QP_TEXT_BYTES];
    bool has_home, has_file, has_contact;
    double least;
    qp_rule_list lines, hosts;
} qp_settings;
typedef struct qp_reason_list { char items[QP_MAX_REASONS][QP_REASON_BYTES]; uint32_t count; } qp_reason_list;
typedef struct qp_run_cfg { const char *openssl_bin, *curl_bin, *settings_path, *home_env; double now_s; bool send_only; } qp_run_cfg;
typedef struct qp_words { char text[QP_WORDS_BYTES]; char *list[QP_WORDS_MOST]; size_t used; uint32_t count; } qp_words;
typedef struct qp_state {
    qp_settings settings;
    linematch_memory match_mem;
    qp_reason_list reasons;
    pproc_t proc;
    pflock lock;
    char settings_buf[QP_WORK_BYTES], json_buf[QP_WORK_BYTES], url_buf[QP_URL_BYTES];
    unsigned char arena_buf[QP_JSON_ARENA_BYTES];
    char claims_buf[QP_WORK_BYTES], token_buf[QP_WORK_BYTES], auth_buf[QP_WORK_BYTES], cfg_buf[QP_CFG_BYTES];
    uint8_t der_buf[QP_WORK_BYTES], pub_buf[QP_WORK_BYTES], raw_sig[QP_SIG_BYTES];
    char log_chunk[QP_LOG_CHUNK], line_buf[QP_LINE_BYTES], status_buf[QP_STATUS_BYTES];
    char path_buf[QP_PATH_BYTES], aux_buf[QP_PATH_BYTES], gone_buf[QP_PATH_BYTES];
    char openssl_bin[QP_PATH_BYTES], curl_bin[QP_PATH_BYTES];
    char word_buf[2][QP_TEXT_BYTES], err_buf[QP_TEXT_BYTES], phones[QP_PHONES_MOST][QP_PATH_BYTES];
    qp_words words;
    uint32_t phone_count;
} qp_state;
typedef struct qp_child_req {
    const char *program;
    char *const *argv;
    const uint8_t *input;
    size_t input_len, output_cap, output_len;
    uint8_t *output;
    uint32_t timeout_s;
    int32_t exit_code;
    bool timed_out;
} qp_child_req;
typedef struct qp_scan_ctx { qp_state *state; size_t line_len; int64_t pos, last_nl; bool matched, line_over, saw_cr; } qp_scan_ctx;
bool qp_utf8_valid(core_str_t text);
size_t qp_b64url_encode(core_str_t src, core_buf_t *out);
bool qp_der_to_raw(core_str_t der, uint8_t raw[QP_SIG_BYTES]);
bool qp_parse_number(core_str_t text, int64_t *out);
bool qp_parse_float(core_str_t text, double *out);
bool qp_now_valid(double now_s);
void qp_format_stamp(int64_t sec, char out[QP_STAMP_BYTES]);
bool qp_build_claims(core_str_t origin, core_str_t contact, int64_t exp_s, core_buf_t *out);
bool qp_build_curl_cfg(const qp_url *url, core_str_t auth_val, core_buf_t *out);
bool qp_parse_settings(core_str_t text, qp_state *state, core_buf_t *err);
bool qp_match_line(const qp_rule_list *list, core_str_t line, linematch_memory *mem);
bool qp_phone_endpoint(core_str_t json, core_arena_t *arena, core_str_t *out);
bool qp_url_check(const qp_settings *cfg, core_str_t raw, qp_url *out, qp_state *state);
bool qp_words_fill(qp_words *words, const char *const *items);
typedef uint64_t (*qp_clock_fn)(void *ctx);
bool qp_drive_child(pproc_t *proc, qp_child_req *req, qp_clock_fn now_ms, void *clock_ctx);
bool qp_run_child(pproc_t *proc, qp_child_req *req);
int32_t qp_openssl_sign(qp_state *state, const qp_run_cfg *cfg, core_str_t key_path, core_str_t text);
int32_t qp_openssl_pubkey(qp_state *state, const qp_run_cfg *cfg, core_str_t key_path);
int32_t qp_curl_post(qp_state *state, const qp_run_cfg *cfg, const qp_url *url, core_str_t auth_val);
int32_t qp_run(qp_state *state, const qp_run_cfg *cfg);
int32_t qp_main_run(int argc, char **argv, qp_state *state);
void qp_find_bin(const char *name, const char *fallback, char out[QP_PATH_BYTES]);
#endif

#include "tools/quietpush/quietpush.h"
#include <string.h>
#include "lib/base/core/parse.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/url/url.h"
bool qp_phone_endpoint(core_str_t json, core_arena_t *arena, core_str_t *out) {
    const json_value_t *root = NULL;
    json_limits_t limits = json_limits_default();
    if (json_parse(arena, json, &limits, (json_output_t){&root, NULL}) != JSON_OK) return false;
    const json_value_t *field = json_type(root) == JSON_OBJECT ? json_obj_get(root, core_str_from_cstr("endpoint")) : NULL;
    return field != NULL && json_get_str(field, out);
}
static bool has_bad_byte(core_str_t raw) {
    size_t pos;
    for (pos = 0; pos < raw.len; pos += 1) { if (http_url_byte_bad((unsigned char)raw.ptr[pos])) return true; }
    return false;
}
static bool split_scheme(core_str_t raw, core_str_t *scheme, core_str_t *rest, char norm[8]) {
    core_str_t head;
    size_t pos;
    if (!core_str_split_once(raw, core_str_from_cstr("://"), &head, rest) || (head.len != 4 && head.len != 5)) return false;
    for (pos = 0; pos < head.len; pos += 1) norm[pos] = core_ascii_lower(head.ptr[pos]);
    *scheme = (core_str_t){norm, head.len};
    return core_str_eq(*scheme, core_str_from_cstr("http")) || core_str_eq(*scheme, core_str_from_cstr("https"));
}
static size_t auth_end_pos(core_str_t rest) {
    size_t pos = 0;
    while (pos < rest.len && rest.ptr[pos] != '/' && rest.ptr[pos] != '?' && rest.ptr[pos] != '#') pos += 1;
    return pos;
}
static bool copy_lower_auth(core_str_t raw_auth, core_buf_t *buf, core_str_t *lower) {
    size_t start = core_buf_len(buf), pos;
    for (pos = 0; pos < raw_auth.len; pos += 1) {
        if (raw_auth.ptr[pos] == '@') return false;
        core_buf_put_char(buf, core_ascii_lower(raw_auth.ptr[pos]));
    }
    *lower = (core_str_t){buf->data + start, core_buf_len(buf) - start};
    return !core_buf_overflow(buf);
}
static bool build_target(core_str_t tail, core_buf_t *buf, core_str_t *target) {
    size_t start = core_buf_len(buf), pos = 0;
    while (pos < tail.len && tail.ptr[pos] != '#') pos += 1;
    if (pos == 0 || tail.ptr[0] != '/') core_buf_put_char(buf, '/');
    core_buf_put(buf, tail.ptr, pos);
    *target = (core_str_t){buf->data + start, core_buf_len(buf) - start};
    return !core_buf_overflow(buf);
}
static bool policy_ok(const qp_settings *cfg, const qp_url *url, bool has_port, linematch_memory *mem) {
    bool is_http = core_str_eq(url->scheme, core_str_from_cstr("http"));
    if (!qp_match_line(&cfg->hosts, url->host, mem)) return false;
    return url->is_test ? is_http : (!is_http && !has_port);
}
bool qp_url_check(const qp_settings *cfg, core_str_t raw, qp_url *out, qp_state *state) {
    core_buf_t buf;
    core_str_t rest, lower_auth;
    memset(out, 0, sizeof *out);
    if (raw.len == 0 || raw.len > QP_URL_BYTES || has_bad_byte(raw)) return false;
    core_buf_start(&buf, state->url_buf, sizeof state->url_buf);
    if (!split_scheme(raw, &out->scheme, &rest, out->scheme_buf)) return false;
    size_t split_at = auth_end_pos(rest);
    if (!copy_lower_auth((core_str_t){rest.ptr, split_at}, &buf, &lower_auth)) return false;
    if (http_authority_parse(lower_auth, &out->host, &out->port) != HTTP_OK) return false;
    out->netloc = lower_auth;
    out->is_test = core_str_eq(out->host, core_str_from_cstr("127.0.0.1"));
    if (!policy_ok(cfg, out, memchr(lower_auth.ptr, ':', lower_auth.len) != NULL, &state->match_mem)) return false;
    return build_target((core_str_t){rest.ptr + split_at, rest.len - split_at}, &buf, &out->target);
}

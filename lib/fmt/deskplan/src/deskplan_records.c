#include <string.h>

#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/deskplan/src/deskplan_internal.h"

enum { HEADER_NAME, HEADER_JOB, HEADER_VERSION, HEADER_TOKENS };

typedef struct deskplan_host_list_t {
    deskplan_host_t *entries;
    uint8_t *count;
    uint32_t limit;
    bool allow_wild;
} deskplan_host_list_t;

bool deskplan_find_control(const deskplan_t *plan, deskplan_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < plan->control_count; idx++) {
        if (deskplan_span_eq(span, plan->controls[idx].name)) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool deskplan_find_screen(const deskplan_t *plan, deskplan_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < plan->screen_count; idx++) {
        if (deskplan_span_eq(span, plan->screens[idx].name)) {
            *out = idx;
            return true;
        }
    }
    return false;
}

void deskplan_mark_ctrl_used(deskplan_parser_t *parser, uint8_t idx) {
    if (idx < DESKPLAN_CONTROLS_MAX) {
        parser->ctrl_used |= ((uint64_t)1u << idx);
    }
}

void deskplan_mark_screen_used(deskplan_parser_t *parser, uint8_t idx) {
    if (idx < DESKPLAN_SCREENS_MAX) {
        parser->screen_used |= (1u << idx);
    }
}

bool deskplan_add_wait(deskplan_parser_t *parser, uint32_t wait_ms, uint32_t col) {
    if (wait_ms > UINT32_MAX - parser->plan->total_wait_ms) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, col);
    }
    parser->plan->total_wait_ms += wait_ms;
    return true;
}

static bool deskplan_parse_header_ver(deskplan_parser_t *parser, deskplan_span_t ver_tok) {
    uint32_t ver = 0;
    if (!deskplan_parse_uint(parser, ver_tok, UINT32_MAX, &ver)) {
        return false;
    }
    if (ver != DESKPLAN_FORMAT_VER) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_VERSION, ver_tok.col);
    }
    parser->plan->format_ver = ver;
    return true;
}

bool deskplan_on_header(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t toks[HEADER_TOKENS] = {{NULL, 0, 0}};
    if (!deskplan_take_exact(parser, &rest, toks, HEADER_TOKENS) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!deskplan_parse_name(parser, toks[HEADER_NAME], parser->plan->name, &parser->plan->name_len)) {
        return false;
    }
    if (!deskplan_lookup_job(toks[HEADER_JOB], &parser->plan->job)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_JOB, toks[HEADER_JOB].col);
    }
    if (!deskplan_parse_header_ver(parser, toks[HEADER_VERSION])) {
        return false;
    }
    parser->phase = DESKPLAN_PHASE_HOST;
    return true;
}

static bool deskplan_add_host(deskplan_parser_t *parser, const deskplan_host_list_t *list, deskplan_span_t tok) {
    deskplan_host_t entry;
    memset(&entry, 0, sizeof entry);
    if (*list->count >= list->limit) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, tok.col);
    }
    if (!deskplan_parse_host(parser, tok, list->allow_wild, &entry)) {
        return false;
    }
    for (uint8_t idx = 0; idx < *list->count; idx++) {
        if (deskplan_span_eq(tok, list->entries[idx].pattern)) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, tok.col);
        }
    }
    list->entries[*list->count] = entry;
    *list->count += 1u;
    return true;
}

bool deskplan_on_host(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_t *plan = parser->plan;
    deskplan_host_list_t list = {plan->hosts, &plan->host_count, DESKPLAN_HOSTS_MAX, true};
    deskplan_span_t tok = {NULL, 0, 0};
    if (!deskplan_take_token(&rest, &tok) || rest.len != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    return deskplan_add_host(parser, &list, tok);
}

bool deskplan_on_frame_host(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_t *plan = parser->plan;
    deskplan_host_list_t list = {plan->frame_hosts, &plan->frame_host_count, DESKPLAN_FRAME_HOSTS_MAX, false};
    deskplan_span_t inner = {NULL, 0, 0};
    return deskplan_unquote(parser, rest, &inner) && deskplan_add_host(parser, &list, inner);
}

static bool deskplan_store_start_host(deskplan_parser_t *parser, deskplan_span_t span) {
    deskplan_start_t *start = &parser->plan->start;
    deskplan_host_t parsed;
    memset(&parsed, 0, sizeof parsed);
    if (!deskplan_parse_host(parser, span, false, &parsed)) {
        return false;
    }
    if (start->scheme == DESKPLAN_SCHEME_HTTP && !deskaddress_is_test_host((core_str_t){span.ptr, span.len})) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SCHEME, span.col);
    }
    for (uint8_t idx = 0; idx < parser->plan->host_count; idx++) {
        if (deskplan_span_eq(span, parser->plan->hosts[idx].pattern)) {
            memcpy(start->host, parsed.pattern, parsed.len + 1u);
            start->host_len = parsed.len;
            return true;
        }
    }
    return deskplan_fail(parser, DESKPLAN_REFUSED_URL_HOST, span.col);
}

static bool deskplan_store_path(deskplan_parser_t *parser, deskplan_span_t span, deskplan_rc bad_rc,
                                char dst[DESKPLAN_PATH_CAP]) {
    if (!deskplan_check_path(parser, span, bad_rc)) {
        return false;
    }
    memcpy(dst, span.ptr, span.len);
    dst[span.len] = '\0';
    return true;
}

static bool deskplan_take_prefix(deskplan_span_t *span, const char *prefix, uint32_t count) {
    if (span->len < count || memcmp(span->ptr, prefix, count) != 0) {
        return false;
    }
    *span = (deskplan_span_t){span->ptr + count, span->len - count, span->col + count};
    return true;
}

static bool deskplan_take_url_host(deskplan_parser_t *parser, deskplan_span_t *rest, deskplan_span_t *host) {
    uint32_t len = 0;
    while (len < rest->len && rest->ptr[len] != '/') {
        if (strchr("@:?#\\", rest->ptr[len]) != NULL) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_URL, rest->col + len);
        }
        len++;
    }
    if (len == 0 || len == rest->len) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_URL, rest->col);
    }
    *host = (deskplan_span_t){rest->ptr, len, rest->col};
    *rest = (deskplan_span_t){rest->ptr + len, rest->len - len, rest->col + len};
    return true;
}

static bool deskplan_parse_start_parts(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_start_t *start = &parser->plan->start;
    deskplan_span_t host = {NULL, 0, 0};
    start->scheme = DESKPLAN_SCHEME_HTTPS;
    if (!deskplan_take_prefix(&rest, "https://", sizeof "https://" - 1u)) {
        start->scheme = DESKPLAN_SCHEME_HTTP;
        if (!deskplan_take_prefix(&rest, "http://", sizeof "http://" - 1u)) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_SCHEME, rest.col);
        }
    }
    if (!deskplan_take_url_host(parser, &rest, &host) || !deskplan_store_start_host(parser, host)) {
        return false;
    }
    return deskplan_store_path(parser, rest, DESKPLAN_REFUSED_URL, start->path) && deskplan_store_u16(rest.len, &start->path_len);
}

bool deskplan_on_start(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t tok = {NULL, 0, 0};
    if (!deskplan_take_token(&rest, &tok) || rest.len != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (tok.len > DESKPLAN_URL_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, tok.col);
    }
    if (!deskplan_parse_start_parts(parser, tok)) {
        return false;
    }
    parser->phase = DESKPLAN_PHASE_SIGNED_IN;
    return true;
}

bool deskplan_on_signed_in(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t kind_tok = {NULL, 0, 0};
    uint8_t kind = 0;
    if (!deskplan_take_token(&rest, &kind_tok) || rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (!deskplan_lookup_ctrl_kind(kind_tok, &kind) || kind != DESKPLAN_CTRL_TEXT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_CONTROL_KIND, kind_tok.col);
    }
    if (!deskplan_parse_quoted(parser, rest, parser->plan->signed_in.text, &parser->plan->signed_in.text_len)) {
        return false;
    }
    parser->plan->signed_in.kind = kind;
    parser->phase = DESKPLAN_PHASE_CONTROL;
    return true;
}

static bool deskplan_fill_control(deskplan_parser_t *parser, const deskplan_span_t toks[2], deskplan_span_t text,
                                  deskplan_control_t *ctrl) {
    uint8_t existing = 0;
    if (!deskplan_parse_name(parser, toks[0], ctrl->name, &ctrl->name_len)) {
        return false;
    }
    if (deskplan_find_control(parser->plan, toks[0], &existing)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, toks[0].col);
    }
    if (!deskplan_lookup_ctrl_kind(toks[1], &ctrl->kind)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_CONTROL_KIND, toks[1].col);
    }
    return deskplan_parse_quoted(parser, text, ctrl->text, &ctrl->text_len);
}

bool deskplan_on_control(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (parser->plan->control_count >= DESKPLAN_CONTROLS_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len == 0) {
        return rest.len == 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    uint8_t idx = parser->plan->control_count;
    if (!deskplan_fill_control(parser, toks, rest, &parser->plan->controls[idx])) {
        return false;
    }
    parser->ctrl_lines[idx] = parser->line_num;
    parser->plan->control_count++;
    return true;
}

bool deskplan_on_forbidden(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_forbidden_t item;
    memset(&item, 0, sizeof item);
    if (parser->plan->forbidden_count >= DESKPLAN_FORBIDDEN_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    if (!deskplan_parse_quoted(parser, rest, item.text, &item.text_len)) {
        return false;
    }
    if (deskplan_judge_name(parser->plan, (core_str_t){item.text, item.text_len}) != DESKPLAN_OK) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, rest.col);
    }
    if (parser->plan->forbidden_count == 0) {
        parser->forbidden_line = parser->line_num;
    }
    parser->plan->forbidden[parser->plan->forbidden_count] = item;
    parser->plan->forbidden_count++;
    return true;
}

static bool deskplan_add_screen_ctrl(deskplan_parser_t *parser, deskplan_span_t tok, deskplan_screen_t *screen, uint64_t *seen) {
    uint8_t ctrl_idx = 0;
    if (screen->control_count >= DESKPLAN_CONTROLS_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, tok.col);
    }
    if (!deskplan_find_control(parser->plan, tok, &ctrl_idx)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, tok.col);
    }
    uint64_t bit = (uint64_t)1u << ctrl_idx;
    if ((*seen & bit) != 0u) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, tok.col);
    }
    *seen |= bit;
    screen->controls[screen->control_count] = ctrl_idx;
    screen->control_count++;
    deskplan_mark_ctrl_used(parser, ctrl_idx);
    return true;
}

static bool deskplan_fill_screen_ctrls(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_screen_t *screen) {
    uint64_t seen = 0;
    while (rest.len > 0) {
        deskplan_span_t tok = {NULL, 0, 0};
        if (!deskplan_take_token(&rest, &tok)) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
        }
        if (!deskplan_add_screen_ctrl(parser, tok, screen, &seen)) {
            return false;
        }
    }
    return true;
}

static bool deskplan_fill_screen(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_screen_t *screen) {
    deskplan_span_t head[2] = {{NULL, 0, 0}};
    uint8_t existing = 0;
    if (!deskplan_take_exact(parser, &rest, head, sizeof head / sizeof head[0])) {
        return false;
    }
    if (!deskplan_parse_name(parser, head[0], screen->name, &screen->name_len)) {
        return false;
    }
    if (deskplan_find_screen(parser->plan, head[0], &existing)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, head[0].col);
    }
    if (!deskplan_store_path(parser, head[1], DESKPLAN_REFUSED_PATH, screen->path) ||
        !deskplan_store_u16(head[1].len, &screen->path_len)) {
        return false;
    }
    return deskplan_fill_screen_ctrls(parser, rest, screen);
}

bool deskplan_on_screen(deskplan_parser_t *parser, deskplan_span_t rest) {
    if (parser->plan->screen_count >= DESKPLAN_SCREENS_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    uint8_t idx = parser->plan->screen_count;
    if (!deskplan_fill_screen(parser, rest, &parser->plan->screens[idx])) {
        return false;
    }
    parser->screen_lines[idx] = parser->line_num;
    parser->plan->screen_count++;
    return true;
}

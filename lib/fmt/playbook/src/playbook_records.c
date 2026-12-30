#include <string.h>

#include "lib/fmt/playbook/src/playbook_internal.h"

enum { HEADER_NAME, HEADER_VERSION, HEADER_WIDTH, HEADER_HEIGHT, HEADER_TOKENS };
enum { CONTROL_NAME, CONTROL_REGION, CONTROL_CROP, CONTROL_QID, CONTROL_TOKENS };
enum { CHECK_SCREEN, CHECK_KIND, CHECK_REGION, CHECK_TOKENS };
enum { CROP_TOLERANCE_LEAST = sizeof ":0" - 1 };

bool playbook_find_control(const playbook_t *book, playbook_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < book->control_count; idx++) {
        if (playbook_span_eq(span, book->controls[idx].name)) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool playbook_find_screen(const playbook_t *book, playbook_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < book->screen_count; idx++) {
        if (playbook_span_eq(span, book->screens[idx].name)) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool playbook_add_wait(playbook_parser_t *parser, uint32_t wait_ms, uint32_t col) {
    if (wait_ms > PLAYBOOK_TOTAL_WAIT_MAX - parser->book->total_wait_ms) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_WAIT_BUDGET, col);
    }
    parser->book->total_wait_ms += wait_ms;
    return true;
}

static bool take_exact(playbook_parser_t *parser, playbook_span_t *rest, playbook_span_t *toks, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        if (!playbook_span_take(rest, &toks[idx])) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest->col);
        }
    }
    return true;
}

static bool check_header_frame(playbook_parser_t *parser, const playbook_span_t toks[HEADER_TOKENS]) {
    uint32_t width = 0;
    uint32_t height = 0;
    if (!playbook_parse_uint(parser, toks[HEADER_WIDTH], UINT32_MAX, &width) ||
        !playbook_parse_uint(parser, toks[HEADER_HEIGHT], UINT32_MAX, &height)) {
        return false;
    }
    if (width != PLAYBOOK_FRAME_W) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_FRAME, toks[HEADER_WIDTH].col);
    }
    if (height != PLAYBOOK_FRAME_H) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_FRAME, toks[HEADER_HEIGHT].col);
    }
    return playbook_store_u16(width, &parser->book->frame_width) &&
           playbook_store_u16(height, &parser->book->frame_height);
}

bool playbook_on_header(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[HEADER_TOKENS] = {{NULL, 0, 0}};
    uint32_t ver = 0;
    if (!take_exact(parser, &rest, toks, HEADER_TOKENS) || rest.len != 0) {
        return rest.len != 0 ? playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!playbook_parse_name(parser, toks[HEADER_NAME], parser->book->name, &parser->book->name_len) ||
        !playbook_parse_uint(parser, toks[HEADER_VERSION], UINT32_MAX, &ver)) {
        return false;
    }
    if (ver != PLAYBOOK_FORMAT_VER) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_VERSION, toks[HEADER_VERSION].col);
    }
    parser->book->format_ver = ver;
    if (!check_header_frame(parser, toks)) {
        return false;
    }
    parser->phase = PHASE_HOST;
    return true;
}

static bool host_exists(const playbook_t *book, playbook_span_t span) {
    for (uint8_t idx = 0; idx < book->host_count; idx++) {
        if (playbook_span_eq(span, book->hosts[idx].name)) {
            return true;
        }
    }
    return false;
}

bool playbook_on_host(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t host_tok = {NULL, 0, 0};
    playbook_host_t entry;
    memset(&entry, 0, sizeof entry);
    if (!playbook_span_take(&rest, &host_tok) || rest.len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (parser->book->host_count >= PLAYBOOK_HOSTS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, host_tok.col);
    }
    if (!playbook_parse_host(parser, host_tok, &entry)) {
        return false;
    }
    if (host_exists(parser->book, host_tok)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, host_tok.col);
    }
    parser->book->hosts[parser->book->host_count] = entry;
    parser->book->host_count++;
    return true;
}

static bool add_precond(playbook_parser_t *parser, playbook_span_t kind_tok) {
    uint8_t kind = 0;
    if (!playbook_lookup_precond(kind_tok, &kind)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_PRECOND, kind_tok.col);
    }
    uint32_t bit = 1u << kind;
    if ((parser->precond_mask & bit) != 0u) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, kind_tok.col);
    }
    parser->precond_mask |= bit;
    parser->book->preconds[parser->book->precond_count] = kind;
    parser->book->precond_count++;
    return true;
}

bool playbook_on_precond(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t kind_tok = {NULL, 0, 0};
    if (!playbook_span_take(&rest, &kind_tok) || rest.len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (parser->book->precond_count >= PLAYBOOK_PRECONDS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, kind_tok.col);
    }
    return add_precond(parser, kind_tok);
}

bool playbook_on_landmark(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t name_tok = {NULL, 0, 0};
    if (!playbook_span_take(&rest, &name_tok) || rest.len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (!playbook_parse_name(parser, name_tok, parser->landmark_name, &parser->landmark_len)) {
        return false;
    }
    parser->landmark_line = parser->line_num;
    parser->landmark_col = name_tok.col;
    parser->phase = PHASE_CONTROL;
    return true;
}

static bool parse_crop_delta(playbook_parser_t *parser, playbook_span_t span, uint8_t *out) {
    uint32_t delta = 0;
    if (!playbook_parse_uint(parser, span, UINT32_MAX, &delta)) {
        return false;
    }
    if (delta > PLAYBOOK_CROP_DELTA_MAX || !playbook_store_u8(delta, out)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, span.col);
    }
    return true;
}

static void split_crop_ref(playbook_span_t span, playbook_span_t *tol_span, playbook_span_t *delta_span) {
    uint32_t tol_start = PLAYBOOK_HEX_LEN + 1u;
    uint32_t tail_len = span.len - tol_start;
    uint32_t colon = 0;
    while (colon < tail_len && span.ptr[tol_start + colon] != ':') {
        colon++;
    }
    tol_span->ptr = span.ptr + tol_start;
    tol_span->len = colon;
    tol_span->col = span.col + tol_start;
    delta_span->ptr = NULL;
    delta_span->len = 0;
    delta_span->col = 0;
    if (colon < tail_len) {
        delta_span->ptr = span.ptr + tol_start + colon + 1u;
        delta_span->len = tail_len - colon - 1u;
        delta_span->col = span.col + tol_start + colon + 1u;
    }
}

static bool parse_crop_hash(playbook_parser_t *parser, playbook_span_t span, playbook_control_t *ctrl) {
    playbook_span_t hex_span = {span.ptr, PLAYBOOK_HEX_LEN, span.col};
    playbook_span_t tol_span = {NULL, 0, 0};
    playbook_span_t delta_span = {NULL, 0, 0};
    uint32_t tol = 0;
    split_crop_ref(span, &tol_span, &delta_span);
    if (!playbook_parse_hex(parser, hex_span, ctrl->crop_hash) ||
        !playbook_parse_uint(parser, tol_span, UINT32_MAX, &tol)) {
        return false;
    }
    if (tol > PLAYBOOK_CROP_TOL_MAX || !playbook_store_u8(tol, &ctrl->crop_tol)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, tol_span.col);
    }
    ctrl->has_crop = 1;
    if (delta_span.ptr == NULL) {
        ctrl->crop_delta = 0;
        return true;
    }
    return parse_crop_delta(parser, delta_span, &ctrl->crop_delta);
}

static bool parse_crop_ref(playbook_parser_t *parser, playbook_span_t span, playbook_control_t *ctrl) {
    if (playbook_span_eq(span, "none")) {
        ctrl->has_crop = 0;
        ctrl->crop_tol = 0;
        ctrl->crop_delta = 0;
        return true;
    }
    if (span.len < PLAYBOOK_HEX_LEN + CROP_TOLERANCE_LEAST || span.ptr[PLAYBOOK_HEX_LEN] != ':') {
        return playbook_fail(parser, PLAYBOOK_REFUSED_HASH, span.col);
    }
    return parse_crop_hash(parser, span, ctrl);
}

static bool parse_control_qid(playbook_parser_t *parser, playbook_span_t span, uint8_t *out) {
    if (playbook_span_eq(span, "none")) {
        *out = PLAYBOOK_QID_NONE;
        return true;
    }
    if (playbook_span_eq(span, "locate_control")) {
        *out = PLAYBOOK_QID_LOCATE_CONTROL;
        return true;
    }
    return playbook_fail(parser, PLAYBOOK_REFUSED_QID, span.col);
}

static bool parse_control_label(playbook_parser_t *parser, playbook_span_t span, playbook_control_t *ctrl) {
    if (span.len < PLAYBOOK_LABEL_MIN || span.ptr == NULL) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, span.col);
    }
    if (span.ptr[0] == ' ' || span.ptr[span.len - 1u] == ' ') {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, span.col);
    }
    if (span.len > PLAYBOOK_LABEL_MAX || !playbook_store_u8(span.len, &ctrl->label_len)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, span.col);
    }
    memcpy(ctrl->label, span.ptr, span.len);
    ctrl->label[span.len] = '\0';
    return true;
}

static bool fill_control(playbook_parser_t *parser, const playbook_span_t toks[CONTROL_TOKENS], playbook_span_t label,
                         playbook_control_t *ctrl) {
    uint8_t existing = 0;
    if (!playbook_parse_name(parser, toks[CONTROL_NAME], ctrl->name, &ctrl->name_len)) {
        return false;
    }
    if (playbook_find_control(parser->book, toks[CONTROL_NAME], &existing)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, toks[CONTROL_NAME].col);
    }
    return playbook_parse_rect(parser, toks[CONTROL_REGION], &ctrl->region) && parse_crop_ref(parser, toks[CONTROL_CROP], ctrl) &&
           parse_control_qid(parser, toks[CONTROL_QID], &ctrl->fallback_qid) && parse_control_label(parser, label, ctrl);
}

bool playbook_on_control(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[CONTROL_TOKENS] = {{NULL, 0, 0}};
    if (parser->book->control_count >= PLAYBOOK_CONTROLS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, rest.col);
    }
    if (!take_exact(parser, &rest, toks, CONTROL_TOKENS)) {
        return false;
    }
    if (!fill_control(parser, toks, rest, &parser->book->controls[parser->book->control_count])) {
        return false;
    }
    parser->book->control_count++;
    return true;
}

static bool add_screen(playbook_parser_t *parser, playbook_span_t name_tok) {
    uint8_t existing = 0;
    playbook_screen_t *screen = &parser->book->screens[parser->book->screen_count];
    if (!playbook_parse_name(parser, name_tok, screen->name, &screen->name_len)) {
        return false;
    }
    if (playbook_find_screen(parser->book, name_tok, &existing)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, name_tok.col);
    }
    parser->current_screen = parser->book->screen_count;
    parser->has_current_screen = 1;
    parser->book->screen_count++;
    return true;
}

bool playbook_on_screen(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t name_tok = {NULL, 0, 0};
    if (!playbook_span_take(&rest, &name_tok) || rest.len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (parser->book->screen_count >= PLAYBOOK_SCREENS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, name_tok.col);
    }
    return add_screen(parser, name_tok);
}

static bool take_crop_operands(playbook_parser_t *parser, playbook_span_t *rest, playbook_span_t *tol_span,
                               playbook_span_t *delta_span) {
    if (!playbook_span_take(rest, tol_span)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest->col);
    }
    if (rest->len == 0) {
        return true;
    }
    if (!playbook_span_take(rest, delta_span) || rest->len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest->col);
    }
    return true;
}

static bool parse_check_crop(playbook_parser_t *parser, playbook_span_t rest, playbook_span_t first,
                             playbook_check_t *check) {
    playbook_span_t tol_span = {NULL, 0, 0};
    playbook_span_t delta_span = {NULL, 0, 0};
    uint32_t tol = 0;
    if (!take_crop_operands(parser, &rest, &tol_span, &delta_span)) {
        return false;
    }
    if (!playbook_parse_hex(parser, first, check->hash) ||
        !playbook_parse_uint(parser, tol_span, UINT32_MAX, &tol)) {
        return false;
    }
    if (tol > PLAYBOOK_CROP_TOL_MAX || !playbook_store_u8(tol, &check->crop_tol)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, tol_span.col);
    }
    return delta_span.ptr == NULL || parse_crop_delta(parser, delta_span, &check->crop_delta);
}

static bool parse_check_tail(playbook_parser_t *parser, playbook_span_t rest, uint8_t kind, playbook_check_t *check) {
    playbook_span_t first = {NULL, 0, 0};
    if (!playbook_span_take(&rest, &first)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    check->crop_delta = 0;
    if (kind == PLAYBOOK_CHECK_CROP) {
        return parse_check_crop(parser, rest, first, check);
    }
    if (rest.len != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (kind == PLAYBOOK_CHECK_HASH) {
        return playbook_parse_hex(parser, first, check->hash);
    }
    return playbook_lookup_qid(first, &check->qid) ? true : playbook_fail(parser, PLAYBOOK_REFUSED_QID, first.col);
}

static bool resolve_check_slot(playbook_parser_t *parser, const playbook_span_t toks[CHECK_TOKENS], playbook_screen_t *screen,
                               uint8_t *kind_out) {
    if (!playbook_span_eq(toks[CHECK_SCREEN], screen->name)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, toks[CHECK_SCREEN].col);
    }
    if (!playbook_lookup_check_kind(toks[CHECK_KIND], kind_out)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_CHECK_KIND, toks[CHECK_KIND].col);
    }
    if (screen->checks[*kind_out].present != 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, toks[CHECK_KIND].col);
    }
    return true;
}

static bool fill_check(playbook_parser_t *parser, playbook_span_t rest, playbook_screen_t *screen) {
    playbook_span_t toks[CHECK_TOKENS] = {{NULL, 0, 0}};
    uint8_t kind = 0;
    if (!take_exact(parser, &rest, toks, CHECK_TOKENS) || !resolve_check_slot(parser, toks, screen, &kind)) {
        return false;
    }
    playbook_check_t *check = &screen->checks[kind];
    if (!playbook_parse_rect(parser, toks[CHECK_REGION], &check->region) || !parse_check_tail(parser, rest, kind, check)) {
        return false;
    }
    check->present = 1;
    check->kind = kind;
    screen->check_count++;
    return true;
}

bool playbook_on_check(playbook_parser_t *parser, playbook_span_t rest) {
    if (!parser->has_current_screen) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    playbook_screen_t *screen = &parser->book->screens[parser->current_screen];
    if (screen->check_count >= PLAYBOOK_CHECKS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, rest.col);
    }
    return fill_check(parser, rest, screen);
}

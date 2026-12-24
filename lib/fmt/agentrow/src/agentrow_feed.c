#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/agentrow/src/agentrow_inner.h"

static bool agentrow_line_begin(agentrow_scan *scan) {
    jpull_limits_t limits = {JPULL_DEPTH_CAP, SIZE_MAX, true};
    agentrow_path_begin(scan);
    scan->met = 0;
    scan->session_len = 0;
    scan->taken_len = 0;
    scan->begun = false;
    return jpull_init(&scan->pull, scan->scratch, sizeof scan->scratch, &limits);
}

bool agentrow_begin(agentrow_scan *scan, const agentrow *row) {
    if (scan == NULL) {
        return false;
    }
    memset(scan, 0, sizeof *scan);
    if (row == NULL || !agentrow_marks_valid(row)) {
        return false;
    }
    scan->row = row;
    scan->take = agentrow_marks_take(row);
    return agentrow_line_begin(scan);
}

static size_t agentrow_keep(char *into, size_t room, const jpull_tok_t *value) {
    bool kept = value->kind == JP_STRING || value->kind == JP_NUMBER;
    if (!kept || value->text.len == 0u || value->text.len > room) {
        return 0;
    }
    memcpy(into, value->text.ptr, value->text.len);
    return value->text.len;
}

static void agentrow_value(agentrow_scan *scan, const jpull_tok_t *value) {
    core_str_t path = {scan->path, scan->path_len};
    if (!agentrow_path_seen(scan)) {
        return;
    }
    agentrow_marks_value(scan, value);
    if (core_str_eq(path, core_str_from_cstr(scan->row->session))) {
        scan->session_len = agentrow_keep(scan->session, sizeof scan->session, value);
    }
    if (scan->take != NULL && core_str_eq(path, core_str_from_cstr(scan->take))) {
        scan->taken_len = agentrow_keep(scan->taken, sizeof scan->taken, value);
    }
}

static void agentrow_token(agentrow_scan *scan, const jpull_tok_t *token) {
    switch (token->kind) {
    case JP_BEGIN_OBJ:
    case JP_BEGIN_ARR:
        agentrow_path_open(scan, token->kind == JP_BEGIN_OBJ);
        break;
    case JP_END_OBJ:
    case JP_END_ARR:
        agentrow_path_close(scan);
        break;
    case JP_KEY:
        agentrow_path_key(scan, token);
        break;
    default:
        agentrow_value(scan, token);
        break;
    }
}

static bool agentrow_pull(agentrow_scan *scan, core_str_t piece, bool last) {
    jpull_tok_t token;
    jpull_kind_t kind;
    if (!jpull_feed(&scan->pull, piece, last)) {
        return false;
    }
    for (kind = jpull_next(&scan->pull, &token); kind < JP_END; kind = jpull_next(&scan->pull, &token)) {
        agentrow_token(scan, &token);
    }
    return kind == JP_END;
}

static bool agentrow_piece(agentrow_scan *scan, core_str_t piece, bool last, agentrow_line *line) {
    bool whole = agentrow_pull(scan, piece, last);
    bool begun = scan->begun || core_str_trim(piece).len > 0u;
    scan->begun = begun;
    if (!last) {
        return false;
    }
    scan->broken += begun && !whole ? 1u : 0u;
    if (whole) {
        line->session = (core_str_t){scan->session, scan->session_len};
        agentrow_marks_read(scan, line);
    }
    return agentrow_line_begin(scan) && whole;
}

static bool agentrow_ready(const agentrow_scan *scan, agentrow_line *line) {
    if (scan == NULL || scan->row == NULL || line == NULL) {
        return false;
    }
    *line = (agentrow_line){AGENTROW_NO_SIGN, {NULL, 0}, {NULL, 0}};
    return true;
}

bool agentrow_feed(agentrow_scan *scan, core_str_t *rest, agentrow_line *line) {
    bool found = false;
    if (!agentrow_ready(scan, line) || rest == NULL || rest->ptr == NULL) {
        return false;
    }
    while (!found && rest->len > 0u) {
        core_str_t piece;
        core_str_t after;
        bool last = core_str_split_once(*rest, core_str_from_cstr("\n"), &piece, &after);
        *rest = after;
        found = agentrow_piece(scan, piece, last, line);
    }
    return found;
}

bool agentrow_finish(agentrow_scan *scan, agentrow_line *line) {
    return agentrow_ready(scan, line) && agentrow_piece(scan, (core_str_t){NULL, 0}, true, line);
}

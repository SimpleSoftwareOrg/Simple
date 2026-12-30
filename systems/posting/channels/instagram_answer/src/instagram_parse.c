#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

enum {
    SIMPLE_EXPECT_NONE = 0,
    SIMPLE_EXPECT_ID = 1,
    SIMPLE_EXPECT_STATUS = 2
};

typedef struct simple_walk {
    instagram_status_verdict *dest;
    size_t id_max;
    uint32_t depth;
    uint8_t expect;
    uint8_t seen_id;
    uint8_t seen_status;
    uint8_t reserved;
} simple_walk;

static instagram_container_state state_from_text(core_str_t text) {
    if (core_str_eq(text, core_str_from_cstr("IN_PROGRESS"))) return INSTAGRAM_STATUS_IN_PROGRESS;
    if (core_str_eq(text, core_str_from_cstr("FINISHED"))) return INSTAGRAM_STATUS_FINISHED;
    if (core_str_eq(text, core_str_from_cstr("ERROR"))) return INSTAGRAM_STATUS_ERROR;
    if (core_str_eq(text, core_str_from_cstr("EXPIRED"))) return INSTAGRAM_STATUS_EXPIRED;
    if (core_str_eq(text, core_str_from_cstr("PUBLISHED"))) return INSTAGRAM_STATUS_PUBLISHED;
    return INSTAGRAM_STATUS_UNKNOWN;
}

static void on_simple_key(simple_walk *walk, const jpull_tok_t *tok, bool want_status) {
    if (tok->overlong || walk->depth != 1) return;
    if (core_str_eq(tok->text, core_str_from_cstr("error"))) { walk->dest->has_error = true; return; }
    if (core_str_eq(tok->text, core_str_from_cstr("id"))) {
        if (walk->seen_id != 0) { walk->dest->malformed = true; return; }
        walk->seen_id = 1;
        walk->expect = SIMPLE_EXPECT_ID;
    } else if (want_status && core_str_eq(tok->text, core_str_from_cstr("status_code"))) {
        if (walk->seen_status != 0) { walk->dest->malformed = true; return; }
        walk->seen_status = 1;
        walk->expect = SIMPLE_EXPECT_STATUS;
    }
}

static void on_simple_string(simple_walk *walk, const jpull_tok_t *tok) {
    if (walk->expect == SIMPLE_EXPECT_ID) {
        if (tok->overlong || !instagram_container_id_valid(tok->text, walk->id_max)) {
            walk->dest->malformed = true;
            return;
        }
        walk->dest->id_bytes = posting_media_to_u8(tok->text.len);
        memcpy(walk->dest->remote_id, tok->text.ptr, tok->text.len);
    } else if (walk->expect == SIMPLE_EXPECT_STATUS) {
        instagram_container_state state = tok->overlong ? INSTAGRAM_STATUS_UNKNOWN : state_from_text(tok->text);
        if (state == INSTAGRAM_STATUS_UNKNOWN) { walk->dest->malformed = true; return; }
        walk->dest->state = state;
    }
}

static void on_simple_value(simple_walk *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_STRING && walk->expect != SIMPLE_EXPECT_NONE) {
        on_simple_string(walk, tok);
    } else if (walk->expect != SIMPLE_EXPECT_NONE) {
        walk->dest->malformed = true;
    }
    walk->expect = SIMPLE_EXPECT_NONE;
}

static void on_simple_tok(simple_walk *walk, const jpull_tok_t *tok, bool want_status) {
    jpull_kind_t kind = tok->kind;
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        if (walk->expect != SIMPLE_EXPECT_NONE) walk->dest->malformed = true;
        walk->depth++;
        walk->expect = SIMPLE_EXPECT_NONE;
        return;
    }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        if (walk->depth > 0) walk->depth--;
        walk->expect = SIMPLE_EXPECT_NONE;
        return;
    }
    if (kind == JP_KEY) { on_simple_key(walk, tok, want_status); return; }
    on_simple_value(walk, tok);
}

static bool init_simple_pull(jpull_t *pull, core_str_t body, instagram_parse_work *work) {
    jpull_limits_t limits = {.max_depth = INSTAGRAM_PARSE_DEPTH_MAX, .max_string = INSTAGRAM_PARSE_TOK_CAP, .skip_overlong = true};
    if (body.len == 0 || body.ptr == NULL || work == NULL) return false;
    return jpull_init(pull, work->tok_room, sizeof work->tok_room, &limits) && jpull_feed(pull, body, true);
}

static bool run_simple_walk(core_str_t body, instagram_parse_work *work, simple_walk *walk, bool want_status) {
    jpull_t pull;
    jpull_tok_t tok;
    if (!init_simple_pull(&pull, body, work) || jpull_next(&pull, &tok) != JP_BEGIN_OBJ) {
        walk->dest->malformed = true;
        return false;
    }
    on_simple_tok(walk, &tok, want_status);
    while (jpull_next(&pull, &tok) != JP_END) {
        if (tok.kind == JP_ERROR || tok.kind == JP_NEED_MORE) { walk->dest->malformed = true; return false; }
        on_simple_tok(walk, &tok, want_status);
        if (walk->dest->malformed || walk->dest->has_error) return false;
    }
    return true;
}

bool instagram_parse_id_body(core_str_t body, size_t max_bytes, instagram_parse_work *work,
                             instagram_status_verdict *dest) {
    simple_walk walk = {.dest = dest, .id_max = max_bytes};
    memset(dest, 0, sizeof *dest);
    if (!run_simple_walk(body, work, &walk, false)) return false;
    if (dest->id_bytes == 0) { dest->malformed = true; return false; }
    return true;
}

bool instagram_parse_status_body(core_str_t body, instagram_parse_work *work, instagram_status_verdict *dest) {
    simple_walk walk = {.dest = dest, .id_max = INSTAGRAM_MEDIA_ID_MAX};
    memset(dest, 0, sizeof *dest);
    if (!run_simple_walk(body, work, &walk, true)) return false;
    if (dest->state == INSTAGRAM_STATUS_UNKNOWN) { dest->malformed = true; return false; }
    return true;
}

static void init_outcome(const outcall_answered *event, instagram_parse_outcome *outcome, channels_done_arg *done) {
    memset(outcome, 0, sizeof *outcome);
    memset(done, 0, sizeof *done);
    outcome->result.go_seq = event->go_seq;
    outcome->result.retry_after_s = event->retry_after_s <= CHANNELS_WAIT_MAX_S ? event->retry_after_s : CHANNELS_WAIT_MAX_S;
    outcome->result.http_status = event->status <= CHANNELS_HTTP_STATUS_MAX ? event->status : 0;
    outcome->result.exchanged = event->exchanged != 0 ? 1 : 0;
    done->flags = event->exchanged != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT;
}

static const uint8_t driver_outcome_table[] = {
    [INSTAGRAM_DRIVER_ANSWERED] = OUTCALL_OUTCOME_OK,
    [INSTAGRAM_DRIVER_UNREACHABLE] = OUTCALL_OUTCOME_UNREACHABLE,
    [INSTAGRAM_DRIVER_TLS] = OUTCALL_OUTCOME_UNREACHABLE,
    [INSTAGRAM_DRIVER_TIMEOUT] = OUTCALL_OUTCOME_TIMEOUT,
    [INSTAGRAM_DRIVER_TOO_LARGE] = OUTCALL_OUTCOME_TOO_LARGE,
    [INSTAGRAM_DRIVER_BAD_ANSWER] = OUTCALL_OUTCOME_BAD_ANSWER,
    [INSTAGRAM_DRIVER_NO_SECRET] = OUTCALL_OUTCOME_NOT_CONFIGURED,
    [INSTAGRAM_DRIVER_BUSY] = OUTCALL_OUTCOME_LIMITED,
    [INSTAGRAM_DRIVER_NO_ROOM] = OUTCALL_OUTCOME_TOO_LARGE,
    [INSTAGRAM_DRIVER_AGAIN] = OUTCALL_OUTCOME_UNKNOWN,
    [10] = OUTCALL_OUTCOME_UNKNOWN,
    [11] = OUTCALL_OUTCOME_UNKNOWN,
    [INSTAGRAM_DRIVER_KEY_LOCKED] = OUTCALL_OUTCOME_KEY_LOCKED,
    [INSTAGRAM_DRIVER_KEY_AWAY] = OUTCALL_OUTCOME_KEY_AWAY
};

static uint8_t map_driver_outcome(const instagram_call_record *record, const outcall_answered *event) {
    uint8_t code = event->outcome;
    uint8_t mapped = OUTCALL_OUTCOME_UNKNOWN;
    if (code <= INSTAGRAM_DRIVER_KEY_AWAY) mapped = driver_outcome_table[code];
    if (mapped == OUTCALL_OUTCOME_UNREACHABLE && event->exchanged != 0) return OUTCALL_OUTCOME_UNKNOWN;
    if (mapped == OUTCALL_OUTCOME_TOO_LARGE && record->operation == CHANNELS_OP_PUBLISH_STEP && event->exchanged != 0) {
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    return mapped;
}

static bool key_was_not_given(uint8_t mapped) {
    return mapped == OUTCALL_OUTCOME_NOT_CONFIGURED || mapped == OUTCALL_OUTCOME_KEY_LOCKED || mapped == OUTCALL_OUTCOME_KEY_AWAY;
}

static void finish_driver_error(const instagram_call_record *record, const outcall_answered *event,
                                instagram_parse_outcome *outcome, channels_done_arg *done) {
    uint8_t mapped = map_driver_outcome(record, event);
    outcome->result.outcome = mapped;
    if (key_was_not_given(mapped)) {
        outcome->result.exchanged = 0;
        done->flags = CHANNELS_DONE_FLAG_NOT_SENT;
    } else if (mapped == OUTCALL_OUTCOME_UNKNOWN) {
        outcome->result.exchanged = 1;
        done->flags = CHANNELS_DONE_FLAG_EXCHANGED;
    }
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static void handle_non_ok_http(const instagram_parse_input *input, instagram_parse_work *work,
                               instagram_parse_outcome *outcome, channels_done_arg *done) {
    instagram_graph_error err;
    uint16_t status = input->event->status;
    if (instagram_parse_graph_error(input->body, work, &err) && err.has_error) {
        instagram_classify_graph_error(input->record, &err, status, outcome);
        return;
    }
    if (status == INSTAGRAM_HTTP_TOO_MANY) outcome->result.outcome = OUTCALL_OUTCOME_LIMITED;
    else if (status == INSTAGRAM_HTTP_UNAUTHORIZED || status == INSTAGRAM_HTTP_FORBIDDEN) {
        outcome->result.outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    } else if (status >= INSTAGRAM_HTTP_SERVER_MIN && status <= INSTAGRAM_HTTP_SERVER_MAX) {
        outcome->result.outcome = OUTCALL_OUTCOME_UNKNOWN;
    } else {
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    }
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static void handle_publish_ok(const instagram_parse_input *input, instagram_parse_work *work,
                              instagram_parse_outcome *outcome, channels_done_arg *done) {
    instagram_status_verdict parsed;
    instagram_graph_error err;
    size_t max_bytes = input->record->operation == CHANNELS_OP_SEND ? INSTAGRAM_CONTAINER_ID_MAX : INSTAGRAM_MEDIA_ID_MAX;
    if (!instagram_parse_id_body(input->body, max_bytes, work, &parsed)) {
        if (parsed.has_error && instagram_parse_graph_error(input->body, work, &err) && err.has_error) {
            instagram_classify_graph_error(input->record, &err, input->event->status, outcome);
            return;
        }
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        memcpy(outcome->result.done_arg, done, sizeof *done);
        return;
    }
    done->remote_id_bytes = parsed.id_bytes;
    memcpy(done->remote_id, parsed.remote_id, parsed.id_bytes);
    if (input->record->operation == CHANNELS_OP_SEND) done->expires_in_s = input->media_count;
    outcome->result.outcome = OUTCALL_OUTCOME_OK;
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static bool copy_container_id(const instagram_call_record *record, const instagram_status_verdict *parsed,
                              channels_done_arg *done) {
    uint8_t id_len = parsed->id_bytes;
    const char *id_ptr = parsed->remote_id;
    size_t limit = parsed->state == INSTAGRAM_STATUS_PUBLISHED ? INSTAGRAM_MEDIA_ID_MAX : INSTAGRAM_CONTAINER_ID_MAX;
    if (id_len == 0) { id_len = record->ref_bytes; id_ptr = record->ref; }
    if (!instagram_container_id_valid((core_str_t){id_ptr, id_len}, limit)) return false;
    done->check_verdict = CHANNELS_CHECK_PRESENT;
    done->remote_id_bytes = id_len;
    memcpy(done->remote_id, id_ptr, id_len);
    return true;
}

static bool names_the_container(const instagram_call_record *record, const instagram_status_verdict *parsed) {
    if (parsed->state == INSTAGRAM_STATUS_PUBLISHED || parsed->id_bytes == 0 || record->ref_bytes == 0) return true;
    return core_str_eq((core_str_t){parsed->remote_id, parsed->id_bytes}, (core_str_t){record->ref, record->ref_bytes});
}

static void fill_container_verdict(const instagram_call_record *record, const instagram_status_verdict *parsed,
                                   instagram_parse_outcome *outcome, channels_done_arg *done) {
    outcome->container_state = parsed->state;
    done->error_code = (uint32_t)parsed->state;
    outcome->result.outcome = OUTCALL_OUTCOME_OK;
    if (!names_the_container(record, parsed)) outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    else if (parsed->state == INSTAGRAM_STATUS_IN_PROGRESS) done->check_verdict = CHANNELS_CHECK_UNSURE;
    else if (parsed->state == INSTAGRAM_STATUS_ERROR || parsed->state == INSTAGRAM_STATUS_EXPIRED) {
        done->check_verdict = CHANNELS_CHECK_ABSENT;
    } else if (!copy_container_id(record, parsed, done)) {
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    }
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static void handle_check_status_ok(const instagram_parse_input *input, instagram_parse_work *work,
                                   instagram_parse_outcome *outcome, channels_done_arg *done) {
    instagram_status_verdict parsed;
    instagram_graph_error err;
    done->expires_in_s = input->media_count <= INSTAGRAM_CAROUSEL_MAX ? input->media_count : 0;
    if (!instagram_parse_status_body(input->body, work, &parsed)) {
        if (parsed.has_error && instagram_parse_graph_error(input->body, work, &err) && err.has_error) {
            instagram_classify_graph_error(input->record, &err, input->event->status, outcome);
            return;
        }
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        memcpy(outcome->result.done_arg, done, sizeof *done);
        return;
    }
    fill_container_verdict(input->record, &parsed, outcome, done);
}

static void copy_list_match(const instagram_list_verdict *list, instagram_parse_outcome *outcome,
                            channels_done_arg *done) {
    done->remote_id_bytes = list->remote_bytes;
    memcpy(done->remote_id, list->remote_id, list->remote_bytes);
    outcome->permalink_bytes = list->permalink_bytes;
    if (list->permalink_bytes > 0) memcpy(outcome->permalink, list->permalink, list->permalink_bytes);
}

static void handle_check_list_ok(const instagram_parse_input *input, instagram_parse_work *work,
                                 instagram_parse_outcome *outcome, channels_done_arg *done) {
    instagram_list_verdict *list = &work->list_verdict;
    instagram_graph_error err;
    instagram_parse_list_body(input->body, input->target, work, list);
    if (list->malformed) {
        if (instagram_parse_graph_error(input->body, work, &err) && err.has_error) {
            instagram_classify_graph_error(input->record, &err, input->event->status, outcome);
            return;
        }
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    } else {
        done->check_verdict = input->is_moved != 0 ? CHANNELS_CHECK_UNSURE : list->verdict;
        if (done->check_verdict == CHANNELS_CHECK_PRESENT) copy_list_match(list, outcome, done);
        outcome->result.outcome = OUTCALL_OUTCOME_OK;
    }
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static void handle_quota_ok(const instagram_parse_input *input, instagram_parse_work *work,
                            instagram_parse_outcome *outcome, channels_done_arg *done) {
    posting_media_quota_verdict parsed;
    instagram_graph_error err;
    if (!posting_media_parse_quota(input->body, work->tok_room, sizeof work->tok_room, &parsed)) {
        if (parsed.malformed && instagram_parse_graph_error(input->body, work, &err) && err.has_error) {
            instagram_classify_graph_error(input->record, &err, input->event->status, outcome);
            return;
        }
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        memcpy(outcome->result.done_arg, done, sizeof *done);
        return;
    }
    done->expires_in_s = parsed.total;
    done->error_code = parsed.used;
    outcome->result.outcome = OUTCALL_OUTCOME_OK;
    memcpy(outcome->result.done_arg, done, sizeof *done);
}

static void dispatch_answered(const instagram_parse_input *input, instagram_parse_work *work,
                              instagram_parse_outcome *outcome, channels_done_arg *done) {
    if (input->event->status < INSTAGRAM_HTTP_OK_MIN || input->event->status > INSTAGRAM_HTTP_OK_MAX) {
        handle_non_ok_http(input, work, outcome, done);
    } else if (input->record->operation == CHANNELS_OP_CHECK && instagram_call_is_quota(input->record)) {
        handle_quota_ok(input, work, outcome, done);
    } else if (input->record->operation == CHANNELS_OP_CHECK && input->record->step == CHANNELS_STEP_CONTAINER) {
        handle_check_status_ok(input, work, outcome, done);
    } else if (input->record->operation == CHANNELS_OP_CHECK) {
        handle_check_list_ok(input, work, outcome, done);
    } else {
        handle_publish_ok(input, work, outcome, done);
    }
}

void instagram_parse_answer(const instagram_parse_input *input, instagram_parse_outcome *outcome) {
    channels_done_arg done;
    void *raw_scratch;
    if (input == NULL || input->record == NULL || input->event == NULL || outcome == NULL) return;
    init_outcome(input->event, outcome, &done);
    if (input->event->outcome != INSTAGRAM_DRIVER_ANSWERED) {
        finish_driver_error(input->record, input->event, outcome, &done);
        return;
    }
    if (input->scratch == NULL) {
        outcome->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        memcpy(outcome->result.done_arg, &done, sizeof done);
        return;
    }
    raw_scratch = input->scratch->bytes;
    dispatch_answered(input, raw_scratch, outcome, &done);
}

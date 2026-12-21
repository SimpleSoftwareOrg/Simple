#include <stddef.h>
#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

enum {
    VERIFY_ANSWER_KEY_NONE = 0,
    VERIFY_ANSWER_KEY_ANSWER = 1,
    VERIFY_ANSWER_KEY_POINT_X = 2,
    VERIFY_ANSWER_KEY_POINT_Y = 3,
    VERIFY_ANSWER_KEY_STEP_ID = 4
};

enum {
    VERIFY_ANSWER_BIT_ANSWER = 1u << 0,
    VERIFY_ANSWER_BIT_POINT_X = 1u << 1,
    VERIFY_ANSWER_BIT_POINT_Y = 1u << 2,
    VERIFY_ANSWER_BIT_STEP_ID = 1u << 3
};

enum {
    VERIFY_ANSWER_JSON_DEPTH = 1,
    VERIFY_ANSWER_STRING_MAX = 16,
    VERIFY_ANSWER_SCRATCH_BYTES = 32
};

typedef struct verify_answer_scan {
    const verify_answer_steps *steps;
    uint32_t seen_mask;
    uint16_t point_x;
    uint16_t point_y;
    uint8_t question_id;
    uint8_t pending_key;
    uint8_t answer_code;
    uint8_t step_id;
} verify_answer_scan;

static bool verify_answer_text_is(core_str_t text, const char *literal) {
    size_t length = strlen(literal);
    return text.ptr != NULL && text.len == length && memcmp(text.ptr, literal, length) == 0;
}

static uint8_t verify_answer_key_code(uint8_t question_id, core_str_t key) {
    if (verify_answer_text_is(key, "answer")) return VERIFY_ANSWER_KEY_ANSWER;
    if (question_id == WORK_QID_LOCATE_CONTROL) {
        if (verify_answer_text_is(key, "x")) return VERIFY_ANSWER_KEY_POINT_X;
        if (verify_answer_text_is(key, "y")) return VERIFY_ANSWER_KEY_POINT_Y;
    }
    if (question_id == WORK_QID_CHOOSE_NEXT_STEP && verify_answer_text_is(key, "id")) {
        return VERIFY_ANSWER_KEY_STEP_ID;
    }
    return VERIFY_ANSWER_KEY_NONE;
}

static uint32_t verify_answer_key_bit(uint8_t key) {
    if (key == VERIFY_ANSWER_KEY_ANSWER) return VERIFY_ANSWER_BIT_ANSWER;
    if (key == VERIFY_ANSWER_KEY_POINT_X) return VERIFY_ANSWER_BIT_POINT_X;
    if (key == VERIFY_ANSWER_KEY_POINT_Y) return VERIFY_ANSWER_BIT_POINT_Y;
    return VERIFY_ANSWER_BIT_STEP_ID;
}

static bool verify_answer_on_key(verify_answer_scan *scan, const jpull_tok_t *tok) {
    uint8_t key;
    uint32_t bit;
    if (tok->overlong) return false;
    key = verify_answer_key_code(scan->question_id, tok->text);
    if (key == VERIFY_ANSWER_KEY_NONE) return false;
    bit = verify_answer_key_bit(key);
    if ((scan->seen_mask & bit) != 0u) return false;
    scan->seen_mask |= bit;
    scan->pending_key = key;
    return true;
}

static uint8_t verify_answer_readback_code(core_str_t text) {
    if (verify_answer_text_is(text, "present")) return WORK_VERIFY_PRESENT;
    if (verify_answer_text_is(text, "absent")) return WORK_VERIFY_ABSENT;
    if (verify_answer_text_is(text, "ambiguous")) return WORK_VERIFY_AMBIGUOUS;
    return WORK_VERIFY_BAD_REPLY;
}

static uint8_t verify_answer_answer_code(uint8_t question_id, core_str_t text) {
    if (question_id == WORK_QID_LOCATE_CONTROL) {
        return verify_answer_text_is(text, "point") ? WORK_VERIFY_POINT : WORK_VERIFY_BAD_REPLY;
    }
    if (question_id == WORK_QID_READBACK_OUTCOME) return verify_answer_readback_code(text);
    if (question_id == WORK_QID_CHOOSE_NEXT_STEP) {
        return verify_answer_text_is(text, "step") ? WORK_VERIFY_YES : WORK_VERIFY_BAD_REPLY;
    }
    if (verify_answer_text_is(text, "yes")) return WORK_VERIFY_YES;
    if (verify_answer_text_is(text, "no")) return WORK_VERIFY_NO;
    return WORK_VERIFY_BAD_REPLY;
}

static bool verify_answer_on_answer(verify_answer_scan *scan, const jpull_tok_t *tok) {
    uint8_t code;
    if (tok->kind != JP_STRING || tok->overlong) return false;
    code = verify_answer_answer_code(scan->question_id, tok->text);
    if (code == WORK_VERIFY_BAD_REPLY) return false;
    scan->answer_code = code;
    return true;
}

static uint16_t verify_answer_u16_of(uint32_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint8_t verify_answer_u8_of(uint32_t value) {
    uint8_t out = 0u;
    if (value > UINT8_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static bool verify_answer_parse_uint(core_str_t text, uint32_t *value) {
    uint32_t accum = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > 10u) return false;
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint32_t digit;
        if (byte < 48u || byte > 57u) return false;
        digit = (uint32_t)(byte - 48u);
        if (accum > (UINT32_MAX - digit) / 10u) return false;
        accum = accum * 10u + digit;
    }
    *value = accum;
    return true;
}

static bool verify_answer_set_number(verify_answer_scan *scan, uint8_t key, uint32_t value) {
    if (key == VERIFY_ANSWER_KEY_POINT_X) {
        if (value >= PLAYBOOK_FRAME_W) return false;
        scan->point_x = verify_answer_u16_of(value);
        return true;
    }
    if (key == VERIFY_ANSWER_KEY_POINT_Y) {
        if (value >= PLAYBOOK_FRAME_H) return false;
        scan->point_y = verify_answer_u16_of(value);
        return true;
    }
    if (value < 1u || value > PLAYBOOK_STEPS_MAX) return false;
    scan->step_id = verify_answer_u8_of(value);
    return true;
}

static bool verify_answer_on_number(verify_answer_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    uint32_t value = 0u;
    if (tok->kind != JP_NUMBER || tok->overlong) return false;
    if (!verify_answer_parse_uint(tok->text, &value)) return false;
    return verify_answer_set_number(scan, key, value);
}

static bool verify_answer_on_value(verify_answer_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending_key;
    scan->pending_key = VERIFY_ANSWER_KEY_NONE;
    if (key == VERIFY_ANSWER_KEY_NONE) return false;
    if (key == VERIFY_ANSWER_KEY_ANSWER) return verify_answer_on_answer(scan, tok);
    return verify_answer_on_number(scan, key, tok);
}

static bool verify_answer_scan_tokens(jpull_t *parser, verify_answer_scan *scan) {
    jpull_tok_t tok;
    if (jpull_next(parser, &tok) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END_OBJ) break;
        if (kind == JP_ERROR || kind == JP_NEED_MORE || kind == JP_END) return false;
        if (kind == JP_KEY) {
            if (!verify_answer_on_key(scan, &tok)) return false;
        } else if (!verify_answer_on_value(scan, &tok)) {
            return false;
        }
    }
    return jpull_next(parser, &tok) == JP_END;
}

static bool verify_answer_steps_ok(const verify_answer_steps *steps) {
    if (steps == NULL || steps->ids == NULL) return false;
    if (steps->count == 0u || steps->count > VERIFY_ANSWER_STEPS_MAX) return false;
    return true;
}

static bool verify_answer_step_allowed(uint8_t step_id, const verify_answer_steps *steps) {
    if (step_id < 1u || step_id > VERIFY_ANSWER_STEPS_MAX) return false;
    if (!verify_answer_steps_ok(steps)) return false;
    for (uint16_t index = 0u; index < steps->count; index++) {
        if (steps->ids[index] == step_id) return true;
    }
    return false;
}

static bool verify_answer_finish(const verify_answer_scan *scan, verify_answer_result *out) {
    uint32_t required = VERIFY_ANSWER_BIT_ANSWER;
    if (scan->answer_code == WORK_VERIFY_BAD_REPLY) return false;
    if (scan->question_id == WORK_QID_LOCATE_CONTROL) {
        required |= VERIFY_ANSWER_BIT_POINT_X | VERIFY_ANSWER_BIT_POINT_Y;
    } else if (scan->question_id == WORK_QID_CHOOSE_NEXT_STEP) {
        required |= VERIFY_ANSWER_BIT_STEP_ID;
    }
    if ((scan->seen_mask & required) != required) return false;
    if ((scan->seen_mask & ~required) != 0u) return false;
    if (scan->question_id == WORK_QID_CHOOSE_NEXT_STEP &&
        !verify_answer_step_allowed(scan->step_id, scan->steps)) return false;
    out->answer_code = scan->answer_code;
    out->point_x = scan->point_x;
    out->point_y = scan->point_y;
    out->step_id = scan->step_id;
    return true;
}

static bool verify_answer_reply_ok(core_str_t reply) {
    if (reply.ptr == NULL || reply.len == 0u) return false;
    return reply.len <= VERIFY_ANSWER_REPLY_MAX;
}

static void verify_answer_clear(verify_answer_result *out) {
    memset(out, 0, sizeof *out);
    out->answer_code = WORK_VERIFY_BAD_REPLY;
}

bool verify_answer_parse(uint8_t question_id, const verify_answer_steps *steps,
                         core_str_t reply, verify_answer_result *out) {
    jpull_t parser;
    jpull_limits_t limits = {VERIFY_ANSWER_JSON_DEPTH, VERIFY_ANSWER_STRING_MAX, false};
    unsigned char scratch[VERIFY_ANSWER_SCRATCH_BYTES];
    verify_answer_scan scan = {0};
    if (out == NULL) return false;
    verify_answer_clear(out);
    if (question_id < WORK_QID_SESSION_ALIVE || question_id > WORK_QID_MAX) return false;
    if (!verify_answer_reply_ok(reply)) return false;
    if (!jpull_init(&parser, scratch, sizeof scratch, &limits)) return false;
    if (!jpull_feed(&parser, reply, true)) return false;
    scan.question_id = question_id;
    scan.steps = steps;
    if (!verify_answer_scan_tokens(&parser, &scan)) return false;
    return verify_answer_finish(&scan, out);
}

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/src/a2uiwire_priv.h"

enum {
    PRESS_SESSION_DIGITS = 16,
    PRESS_DIGIT_BITS = 4,
    PRESS_DIGIT_MASK = 15,
    PRESS_EXTENSIONS_DEPTH = 1,
    PRESS_NUMBER_DEPTH = 2
};

typedef struct press_walk_t {
    size_t depth;
    size_t groups;
    size_t numbers;
    bool inside;
    bool named;
    bool right;
    a2ui_press_t press;
} press_walk_t;

static const char press_extensions_key[] = "extensions";
static const char press_number_key[] = "org_simplesoftware_jui_press";
static const char press_answer_head[] = "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"";
static const char press_answer_tail[] = "\"}}";

static bool press_session_read(core_str_t text, uint64_t *session) {
    uint64_t value = 0;
    for (size_t place = 0; place < text.len; place++) {
        int digit = core_parse_hex_nibble(text.ptr[place]);
        if (digit < 0 || core_ascii_lower(text.ptr[place]) != text.ptr[place]) {
            return false;
        }
        value = value << PRESS_DIGIT_BITS | (uint64_t)digit;
    }
    *session = value;
    return true;
}

static bool press_input_read(core_str_t text, uint32_t *input) {
    uint64_t value = 0;
    if (text.len > 1u && text.ptr[0] == '0') {
        return false;
    }
    if (!core_parse_u64(text, &value) || value > UINT32_MAX) {
        return false;
    }
    *input = value & UINT32_MAX;
    return true;
}

static bool press_text_read(core_str_t text, a2ui_press_t *press) {
    core_str_t session;
    core_str_t input;
    return core_str_split_once(text, core_str_from_cstr("-"), &session, &input) &&
           session.len == PRESS_SESSION_DIGITS && press_session_read(session, &press->session) &&
           press_input_read(input, &press->input);
}

static void press_text_write(core_buf_t *out, const a2ui_press_t *press) {
    for (unsigned int left = PRESS_SESSION_DIGITS; left > 0; left--) {
        uint64_t digit = press->session >> ((left - 1u) * PRESS_DIGIT_BITS) & PRESS_DIGIT_MASK;
        core_buf_put_char(out, "0123456789abcdef"[digit]);
    }
    core_buf_put_char(out, '-');
    core_buf_put_u64(out, press->input);
}

static void press_walk_key(press_walk_t *walk, core_str_t key) {
    if (walk->depth == PRESS_EXTENSIONS_DEPTH) {
        walk->inside = a2ui_str_eq_cstr(key, press_extensions_key);
        walk->groups += walk->inside ? 1u : 0u;
    } else if (walk->depth == PRESS_NUMBER_DEPTH && walk->inside) {
        walk->named = a2ui_str_eq_cstr(key, press_number_key);
        walk->numbers += walk->named ? 1u : 0u;
    }
}

static void press_walk_token(press_walk_t *walk, const jpull_tok_t *tok) {
    bool named = walk->named;
    walk->named = false;
    if (tok->kind == JP_KEY) {
        press_walk_key(walk, tok->text);
    } else if (tok->kind == JP_BEGIN_OBJ || tok->kind == JP_BEGIN_ARR) {
        walk->depth++;
    } else if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        walk->depth--;
    } else if (named && tok->kind == JP_STRING) {
        walk->right = press_text_read(tok->text, &walk->press);
    }
}

void a2ui_press_find(a2ui_scratch_t *scratch, core_str_t line, a2ui_action_t *action) {
    core_str_t metadata = {line.ptr + action->metadata.offset, action->metadata.len};
    if (!action->has_metadata || !a2ui_pull_start(scratch, metadata)) {
        return;
    }
    press_walk_t walk;
    jpull_tok_t tok;
    memset(&walk, 0, sizeof walk);
    while (jpull_next(&scratch->pull, &tok) < JP_END) {
        press_walk_token(&walk, &tok);
    }
    if (walk.right && walk.groups == 1u && walk.numbers == 1u) {
        action->has_press = true;
        action->press = walk.press;
    }
}

bool a2ui_press_of(const a2ui_in_event_t *event, a2ui_press_t *press) {
    if (press == NULL) {
        return false;
    }
    memset(press, 0, sizeof *press);
    if (event == NULL || !event->action.has_press) {
        return false;
    }
    *press = event->action.press;
    return true;
}

a2ui_out_rc_t a2ui_encode_answered(core_buf_t *out, const a2ui_press_t *press) {
    if (out == NULL || press == NULL) {
        return A2UI_OUT_BAD_ARG;
    }
    size_t start_len = core_buf_len(out);
    core_buf_put_str(out, core_str_from_cstr(press_answer_head));
    press_text_write(out, press);
    core_buf_put_str(out, core_str_from_cstr(press_answer_tail));
    core_buf_put_char(out, '\n');
    if (core_buf_overflow(out)) {
        core_buf_truncate(out, start_len);
        return A2UI_OUT_OVERFLOW;
    }
    return A2UI_OUT_OK;
}

static bool press_answer_read(core_str_t line, a2ui_press_t *press) {
    core_str_t before;
    core_str_t number;
    core_str_t after;
    return core_str_split_once(line, core_str_from_cstr(press_answer_head), &before, &number) && before.len == 0 &&
           core_str_split_once(number, core_str_from_cstr(press_answer_tail), &number, &after) &&
           (after.len == 0 || a2ui_str_eq_cstr(after, "\n")) && press_text_read(number, press);
}

bool a2ui_answered_of(core_str_t line, a2ui_press_t *press) {
    a2ui_press_t found = {0, 0};
    if (press == NULL) {
        return false;
    }
    bool good = press_answer_read(line, &found);
    *press = good ? found : (a2ui_press_t){0, 0};
    return good;
}

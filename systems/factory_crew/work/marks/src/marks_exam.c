#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/marks/src/marks_glue.h"

typedef struct marks_cursor {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t pos;
    marks_exam_err *err;
} marks_cursor;

typedef struct marks_slice {
    uint32_t start;
    uint32_t len;
} marks_slice;

typedef struct marks_name_map {
    const char *name;
    uint8_t code;
} marks_name_map;

typedef struct marks_choice_spec {
    const char *prefix;
    const marks_name_map *table;
    uint32_t count;
    uint8_t field;
    uint8_t reserved[3];
} marks_choice_spec;

typedef struct marks_num_spec {
    uint64_t most;
    uint8_t field;
    uint8_t reserved[7];
} marks_num_spec;

static const marks_name_map job_names[] = {
    {"analyst", CREW_JOB_ANALYST},
    {"designer", CREW_JOB_DESIGNER},
    {"critic", CREW_JOB_CRITIC},
    {"coder", CREW_JOB_CODER},
    {"reader", CREW_JOB_READER},
    {"investigator", CREW_JOB_INVESTIGATOR},
    {"clerk", CREW_JOB_CLERK},
    {"lead", CREW_JOB_LEAD},
    {"answerer", CREW_JOB_ANSWERER},
};

static const marks_name_map vendor_names[] = {
    {"anthropic", CREW_ANTHROPIC},
    {"google", CREW_GOOGLE},
    {"opencode", CREW_OPENCODE},
};

static const marks_name_map program_names[] = {
    {"claude", CREW_CLAUDE_CODE},
    {"agy", CREW_ANTIGRAVITY},
    {"opencode", CREW_OPENCODE_PROGRAM},
};

static const marks_name_map effort_names[] = {
    {"not-set", CREW_EFFORT_NOT_SET},
    {"low", CREW_EFFORT_LOW},
    {"medium", CREW_EFFORT_MEDIUM},
    {"high", CREW_EFFORT_HIGH},
    {"higher", CREW_EFFORT_HIGHER},
    {"most", CREW_EFFORT_MOST},
};

static bool fail_exam(marks_exam_err *err, uint32_t offset, uint8_t field, uint8_t code) {
    if (err != NULL) *err = (marks_exam_err){.offset = offset, .field = field, .code = code};
    return false;
}

static bool is_alpha_num(unsigned char chr) {
    return (chr >= 'a' && chr <= 'z') || (chr >= 'A' && chr <= 'Z') || (chr >= '0' && chr <= '9');
}

static bool is_lower_num(unsigned char chr) {
    return (chr >= 'a' && chr <= 'z') || (chr >= '0' && chr <= '9');
}

static bool is_model_tail(unsigned char chr) {
    return is_alpha_num(chr) || chr == '_' || chr == '.' || chr == '/' || chr == '-';
}

bool marks_model_name_ok(const unsigned char *bytes, uint32_t len) {
    if (bytes == NULL || len == 0 || len > CREW_MODEL_MOST) return false;
    if (!is_alpha_num(bytes[0])) return false;
    for (uint32_t idx = 1; idx < len; idx++) {
        if (!is_model_tail(bytes[idx])) return false;
    }
    return true;
}

static bool arm_name_ok(const unsigned char *bytes, uint32_t len) {
    if (len == 0 || len > MARKS_ARM_MOST || !is_lower_num(bytes[0])) return false;
    for (uint32_t idx = 1; idx < len; idx++) {
        if (!is_lower_num(bytes[idx]) && bytes[idx] != '-') return false;
    }
    return true;
}

static bool is_bad_ctrl(unsigned char chr) {
    return chr == '\0' || chr == '\r' || chr == '\t' || chr == '\n';
}

static bool take_token(marks_cursor *cur, uint8_t field, marks_slice *tok) {
    if (field != MARKS_FIELD_HEAD) {
        if (cur->pos >= cur->len) return fail_exam(cur->err, cur->pos, field, MARKS_EXAM_MISSING);
        if (cur->bytes[cur->pos] != ' ') return fail_exam(cur->err, cur->pos, field, MARKS_EXAM_BAD_VALUE);
        cur->pos++;
    }
    tok->start = cur->pos;
    if (cur->pos >= cur->len) return fail_exam(cur->err, cur->pos, field, MARKS_EXAM_MISSING);
    if (cur->bytes[cur->pos] == ' ') return fail_exam(cur->err, cur->pos, field, MARKS_EXAM_BAD_VALUE);
    while (cur->pos < cur->len && cur->bytes[cur->pos] != ' ') {
        if (is_bad_ctrl(cur->bytes[cur->pos])) return fail_exam(cur->err, cur->pos, field, MARKS_EXAM_BAD_VALUE);
        cur->pos++;
    }
    tok->len = cur->pos - tok->start;
    return true;
}

static bool take_keyed(marks_cursor *cur, uint8_t field, const char *prefix, marks_slice *val) {
    marks_slice tok = {0};
    uint32_t pre_len = strlen(prefix) & UINT32_MAX;
    if (!take_token(cur, field, &tok)) return false;
    if (tok.len < pre_len || memcmp(cur->bytes + tok.start, prefix, pre_len) != 0) {
        return fail_exam(cur->err, tok.start, field, MARKS_EXAM_BAD_KEY);
    }
    val->start = tok.start + pre_len;
    val->len = tok.len - pre_len;
    return val->len > 0 ? true : fail_exam(cur->err, val->start, field, MARKS_EXAM_BAD_VALUE);
}

static bool hex_nibble(unsigned char chr, uint8_t *nibble) {
    if (chr >= '0' && chr <= '9') {
        *nibble = (chr - '0') & UINT8_MAX;
        return true;
    }
    if (chr >= 'a' && chr <= 'f') {
        *nibble = (chr - 'a' + 10) & UINT8_MAX;
        return true;
    }
    return false;
}

static bool parse_digest(marks_cursor *cur, marks_exam_parsed *parsed) {
    marks_slice val = {0};
    if (!take_keyed(cur, MARKS_FIELD_DIGEST, "digest=", &val)) return false;
    if (val.len != CREW_DIGEST_BYTES * 2) return fail_exam(cur->err, val.start, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE);
    for (uint32_t idx = 0; idx < CREW_DIGEST_BYTES; idx++) {
        uint8_t high = 0;
        uint8_t low = 0;
        if (!hex_nibble(cur->bytes[val.start + idx * 2], &high)) {
            return fail_exam(cur->err, val.start + idx * 2, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE);
        }
        if (!hex_nibble(cur->bytes[val.start + idx * 2 + 1], &low)) {
            return fail_exam(cur->err, val.start + idx * 2 + 1, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE);
        }
        parsed->digest[idx] = ((high << 4u) | low) & UINT8_MAX;
    }
    return true;
}

static bool parse_choice(marks_cursor *cur, const marks_choice_spec *spec, uint8_t *code) {
    marks_slice val = {0};
    if (!take_keyed(cur, spec->field, spec->prefix, &val)) return false;
    for (uint32_t idx = 0; idx < spec->count; idx++) {
        uint32_t name_len = strlen(spec->table[idx].name) & UINT32_MAX;
        if (val.len == name_len && memcmp(cur->bytes + val.start, spec->table[idx].name, name_len) == 0) {
            *code = spec->table[idx].code;
            return true;
        }
    }
    return fail_exam(cur->err, val.start, spec->field, MARKS_EXAM_BAD_VALUE);
}

static bool parse_number(marks_cursor *cur, const marks_slice *val, const marks_num_spec *spec, uint64_t *num) {
    uint64_t acc = 0;
    if (val->len > 1 && cur->bytes[val->start] == '0') {
        return fail_exam(cur->err, val->start, spec->field, MARKS_EXAM_BAD_VALUE);
    }
    for (uint32_t idx = 0; idx < val->len; idx++) {
        unsigned char chr = cur->bytes[val->start + idx];
        if (chr < '0' || chr > '9') return fail_exam(cur->err, val->start + idx, spec->field, MARKS_EXAM_BAD_VALUE);
        uint64_t digit = chr - '0';
        if (idx >= MARKS_NUMBER_DIGITS_MOST || acc > (spec->most - digit) / 10u) {
            return fail_exam(cur->err, val->start + idx, spec->field, MARKS_EXAM_OVERFLOW);
        }
        acc = acc * 10u + digit;
    }
    *num = acc;
    return true;
}

static bool parse_opt_number(marks_cursor *cur, uint8_t field, const char *prefix, uint64_t *num) {
    marks_slice val = {0};
    marks_num_spec spec = {.most = INT64_MAX, .field = field};
    if (!take_keyed(cur, field, prefix, &val)) return false;
    if (val.len == 1 && cur->bytes[val.start] == '-') {
        *num = 0;
        return true;
    }
    return parse_number(cur, &val, &spec, num);
}

static bool parse_head(marks_cursor *cur) {
    marks_slice tok = {0};
    if (!take_token(cur, MARKS_FIELD_HEAD, &tok)) return false;
    if (tok.len != 4 || memcmp(cur->bytes + tok.start, "exam", 4) != 0) {
        return fail_exam(cur->err, tok.start, MARKS_FIELD_HEAD, MARKS_EXAM_BAD_HEAD);
    }
    if (!take_token(cur, MARKS_FIELD_VERSION, &tok)) return false;
    if (tok.len != 1 || cur->bytes[tok.start] != '1') {
        return fail_exam(cur->err, tok.start, MARKS_FIELD_VERSION, MARKS_EXAM_BAD_VERSION);
    }
    return true;
}

static bool parse_meta(marks_cursor *cur, marks_exam_parsed *parsed) {
    marks_choice_spec job_spec = {"job=", job_names, sizeof job_names / sizeof job_names[0], MARKS_FIELD_JOB, {0}};
    marks_choice_spec vendor_spec = {"vendor=", vendor_names, sizeof vendor_names / sizeof vendor_names[0],
                                     MARKS_FIELD_VENDOR, {0}};
    marks_choice_spec prog_spec = {"program=", program_names, sizeof program_names / sizeof program_names[0],
                                   MARKS_FIELD_PROGRAM, {0}};
    if (!parse_digest(cur, parsed)) return false;
    if (!parse_choice(cur, &job_spec, &parsed->job)) return false;
    if (!parse_choice(cur, &vendor_spec, &parsed->vendor)) return false;
    return parse_choice(cur, &prog_spec, &parsed->program);
}

static bool parse_names_and_effort(marks_cursor *cur, marks_exam_parsed *parsed) {
    marks_choice_spec eff_spec = {"effort=", effort_names, sizeof effort_names / sizeof effort_names[0],
                                  MARKS_FIELD_EFFORT, {0}};
    marks_slice val = {0};
    if (!take_keyed(cur, MARKS_FIELD_MODEL, "model=", &val)) return false;
    if (!marks_model_name_ok(cur->bytes + val.start, val.len)) {
        return fail_exam(cur->err, val.start, MARKS_FIELD_MODEL, MARKS_EXAM_BAD_VALUE);
    }
    parsed->model_bytes = val.len & UINT16_MAX;
    memcpy(parsed->model, cur->bytes + val.start, val.len);
    if (!parse_choice(cur, &eff_spec, &parsed->effort)) return false;
    if (!take_keyed(cur, MARKS_FIELD_ARM, "arm=", &val)) return false;
    if (!arm_name_ok(cur->bytes + val.start, val.len)) {
        return fail_exam(cur->err, val.start, MARKS_FIELD_ARM, MARKS_EXAM_BAD_VALUE);
    }
    parsed->arm_bytes = val.len & UINT16_MAX;
    memcpy(parsed->arm, cur->bytes + val.start, val.len);
    return true;
}

static bool parse_scores(marks_cursor *cur, marks_exam_parsed *parsed) {
    marks_slice right_val = {0};
    marks_slice asked_val = {0};
    marks_num_spec spec = {.most = UINT16_MAX, .field = MARKS_FIELD_RIGHT};
    uint64_t num = 0;
    if (!take_keyed(cur, MARKS_FIELD_RIGHT, "right=", &right_val)) return false;
    if (!parse_number(cur, &right_val, &spec, &num)) return false;
    parsed->right = num & UINT16_MAX;
    spec.field = MARKS_FIELD_ASKED;
    if (!take_keyed(cur, MARKS_FIELD_ASKED, "asked=", &asked_val)) return false;
    if (!parse_number(cur, &asked_val, &spec, &num)) return false;
    parsed->asked = num & UINT16_MAX;
    if (parsed->asked == 0) return fail_exam(cur->err, asked_val.start, MARKS_FIELD_ASKED, MARKS_EXAM_ASKED_ZERO);
    if (parsed->right > parsed->asked) {
        return fail_exam(cur->err, right_val.start, MARKS_FIELD_RIGHT, MARKS_EXAM_RIGHT_OVER_ASKED);
    }
    return true;
}

static bool parse_costs(marks_cursor *cur, marks_exam_parsed *parsed) {
    marks_slice val = {0};
    marks_num_spec sec_spec = {.most = UINT32_MAX, .field = MARKS_FIELD_SECONDS};
    uint64_t num = 0;
    if (!take_keyed(cur, MARKS_FIELD_SECONDS, "seconds=", &val)) return false;
    if (!parse_number(cur, &val, &sec_spec, &num)) return false;
    parsed->seconds = num & UINT32_MAX;
    if (!parse_opt_number(cur, MARKS_FIELD_TOKENS, "tokens=", &parsed->tokens)) return false;
    parsed->tokens_known = cur->bytes[cur->pos - 1u] != '-' ? 1 : 0;
    if (!parse_opt_number(cur, MARKS_FIELD_PRICE, "price=", &parsed->list_price)) return false;
    parsed->price_known = cur->bytes[cur->pos - 1u] != '-' ? 1 : 0;
    return cur->pos == cur->len ? true : fail_exam(cur->err, cur->pos, MARKS_FIELD_END, MARKS_EXAM_EXTRA);
}

static bool prepare_exam_input(marks_cursor *cur) {
    if (cur->bytes == NULL || cur->len == 0) return fail_exam(cur->err, 0, MARKS_FIELD_HEAD, MARKS_EXAM_EMPTY);
    if (cur->len > CREW_TEXT_MOST) return fail_exam(cur->err, CREW_TEXT_MOST, MARKS_FIELD_END, MARKS_EXAM_TOO_LONG);
    if (cur->bytes[cur->len - 1] == '\n') cur->len--;
    return cur->len > 0 ? true : fail_exam(cur->err, 0, MARKS_FIELD_HEAD, MARKS_EXAM_EMPTY);
}

bool marks_parse_exam(const unsigned char *bytes, uint32_t len, marks_exam_parsed *parsed, marks_exam_err *err) {
    marks_cursor cur = {.bytes = bytes, .len = len, .pos = 0, .err = err};
    if (parsed != NULL) memset(parsed, 0, sizeof *parsed);
    if (err != NULL) memset(err, 0, sizeof *err);
    if (parsed == NULL || !prepare_exam_input(&cur)) return false;
    if (!parse_head(&cur) || !parse_meta(&cur, parsed)) return false;
    if (!parse_names_and_effort(&cur, parsed)) return false;
    return parse_scores(&cur, parsed) && parse_costs(&cur, parsed);
}

#include "lib/mod/landing/catalog/tests/landing_kit_text.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/landquestion/landquestion.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { TREE_BYTES = 64, WHOLE_TARGETS = 40, WHOLE_CHECKS = 12 };

static uint8_t questions[LANDING_KIT_QUESTIONS][LANDING_DIGEST_BYTES];
static bool known[LANDING_KIT_QUESTIONS];
static landquestion question;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

void landing_kit_forget(void) {
    memset(known, 0, sizeof known);
}

void landing_kit_hex(core_buf_t *into, const uint8_t *bytes, uint32_t count) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_char(into, digits[bytes[index] >> 4]);
        core_buf_put_char(into, digits[bytes[index] & 15]);
    }
}

static bool question_number(core_str_t name, uint64_t *number) {
    if (!core_str_starts_with(name, word("q"))) return false;
    return core_parse_u64((core_str_t){name.ptr + 1, name.len - 1}, number) && *number < LANDING_KIT_QUESTIONS;
}

bool landing_kit_digest(core_str_t name, uint8_t digest[LANDING_DIGEST_BYTES]) {
    uint64_t number = 0;
    if (question_number(name, &number) && known[number]) {
        memcpy(digest, questions[number], LANDING_DIGEST_BYTES);
        return true;
    }
    memset(digest, 0, LANDING_DIGEST_BYTES);
    return core_str_eq(name, word("0")) || sha256_of(name.ptr, name.len, digest);
}

bool landing_kit_id(core_str_t name, uint8_t digest[LANDING_DIGEST_BYTES]) {
    if (!landing_kit_digest(name, digest)) return false;
    memset(digest + LANDING_ID_BYTES_LEAST, 0, LANDING_DIGEST_BYTES - LANDING_ID_BYTES_LEAST);
    return true;
}

static core_str_t value_of(core_str_t line, const char *field) {
    core_str_t value;
    if (!core_str_split_once(line, word(field), NULL, &value)) return (core_str_t){NULL, 0};
    core_str_split_once(value, word(" "), &value, NULL);
    return value;
}

static bool tree_name(core_str_t name, char *room, core_str_t *tree) {
    uint8_t digest[LANDING_DIGEST_BYTES];
    core_buf_t into;
    if (!core_buf_init(&into, room, TREE_BYTES) || !landing_kit_id(name, digest)) return false;
    core_buf_put_str(&into, word("git:"));
    landing_kit_hex(&into, digest, LANDING_ID_BYTES_LEAST);
    *tree = core_buf_str(&into);
    return !core_buf_overflow(&into);
}

static bool fill_tools(void) {
    return landing_kit_digest(word("r1"), question.rules_ahead.bytes) && landing_kit_digest(word("i1"), question.image_ahead.bytes) &&
           landing_kit_digest(word("p1"), question.program_ahead.bytes) && landing_kit_digest(word("j1"), question.judge.bytes);
}

static bool fill(core_str_t line, core_str_t name) {
    static char rooms[2][TREE_BYTES];
    uint64_t use = 0;
    memset(&question, 0, sizeof question);
    if (!core_parse_u64(value_of(line, " use="), &use) || use > LANDING_USE_CHECK) return false;
    if (!tree_name(value_of(line, " tree="), rooms[0], &question.tree)) return false;
    if (!tree_name(value_of(line, " ahead="), rooms[1], &question.tree_ahead)) return false;
    question.use = use & LANDING_USE_CHECK;
    question.target_count = use == LANDING_USE_CHECK ? 1 : WHOLE_TARGETS;
    question.required_checks_ahead = use == LANDING_USE_CHECK ? 1 : WHOLE_CHECKS;
    return sha256_of(name.ptr, name.len, question.targets.bytes) && fill_tools();
}

bool landing_kit_question(core_str_t line, core_buf_t *text) {
    core_str_t name = value_of(line, " question=");
    uint64_t number = 0;
    if (!question_number(name, &number) || !fill(line, name)) return false;
    if (landquestion_write(text, &question) != LANDQUESTION_FINE) return false;
    if (known[number] && memcmp(questions[number], question.digest.bytes, LANDING_DIGEST_BYTES) != 0) return false;
    memcpy(questions[number], question.digest.bytes, LANDING_DIGEST_BYTES);
    known[number] = true;
    return true;
}

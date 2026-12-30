#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

typedef enum ask_answer { ASK_NO = 0, ASK_YES, ASK_OTHER } ask_answer;

typedef enum ask_kind { ASK_UNKNOWN = 0, ASK_SAME, ASK_DIFFERENT, ASK_EQUAL, ASK_UNEQUAL, ASK_LESS, ASK_LESS_EQUAL, ASK_GREATER, ASK_GREATER_EQUAL } ask_kind;

enum { LEFT_WORD, SIGN_WORD, RIGHT_WORD, COMPARE_WORDS };
enum { LETTER_SIGN = sizeof "-e" - 1, SIGN_AND_TEXT = 2, NEGATED_LEAST = 2, NEGATED_MOST = COMPARE_WORDS + 1 };

typedef struct ask_sign {
    const char *name;
    ask_kind kind;
} ask_sign;

typedef struct ask_words {
    const core_str_t *words;
    size_t count;
} ask_words;

static const ask_sign g_signs[] = {
    {"=", ASK_SAME},   {"==", ASK_SAME},       {"!=", ASK_DIFFERENT}, {"-eq", ASK_EQUAL},         {"-ne", ASK_UNEQUAL},
    {"-lt", ASK_LESS}, {"-le", ASK_LESS_EQUAL}, {"-gt", ASK_GREATER},  {"-ge", ASK_GREATER_EQUAL},
};

static ask_kind kind_of(core_str_t word) {
    for (size_t index = 0; index < sizeof g_signs / sizeof g_signs[0]; index++) {
        if (shread_is(word, g_signs[index].name)) return g_signs[index].kind;
    }
    return ASK_UNKNOWN;
}

static ask_answer answer(bool yes) {
    return yes ? ASK_YES : ASK_NO;
}

static bool read_signed(core_str_t text, int64_t *number) {
    uint64_t digits = 0;
    bool negative = shread_begins(text, '-');
    if (negative) text = shread_behind(text, 1);
    if (!shread_number(text, &digits)) return false;
    *number = negative ? -(int64_t)digits : (int64_t)digits;
    return true;
}

static ask_answer ask_order(core_str_t left, ask_kind kind, core_str_t right) {
    int64_t low = 0;
    int64_t high = 0;
    if (!read_signed(left, &low) || !read_signed(right, &high)) return ASK_OTHER;
    if (kind == ASK_EQUAL) return answer(low == high);
    if (kind == ASK_UNEQUAL) return answer(low != high);
    if (kind == ASK_LESS) return answer(low < high);
    if (kind == ASK_LESS_EQUAL) return answer(low <= high);
    if (kind == ASK_GREATER) return answer(low > high);
    return answer(low >= high);
}

static ask_answer ask_two(core_str_t left, ask_kind kind, core_str_t right) {
    if (kind == ASK_SAME) return answer(core_str_eq(left, right));
    if (kind == ASK_DIFFERENT) return answer(!core_str_eq(left, right));
    return ask_order(left, kind, right);
}

static ask_answer ask_row(const treerows_row *row, uint8_t letter) {
    bool folder = shread_is_folder(row);
    if (letter == 'd') return answer(folder);
    if (letter == 'f') return answer(!folder && row->mode != TREEROWS_LINK);
    if (letter == 's') return answer(shread_size(row) != 0);
    if (letter == 'x') return answer(folder || row->mode == TREEROWS_EXECUTABLE);
    if (letter == 'L' || letter == 'h') return answer(!folder && row->mode == TREEROWS_LINK);
    return ASK_YES;
}

static ask_answer ask_one(shread_run *run, core_str_t sign, core_str_t text) {
    uint8_t letter = sign.len == LETTER_SIGN && sign.ptr[0] == '-' ? shread_byte(sign, 1) : 0;
    if (letter == 'n') return answer(text.len != 0);
    if (letter == 'z') return answer(text.len == 0);
    if (letter == '\0' || strchr("efdsrxLh", letter) == NULL) return ASK_OTHER;
    shread_found found = shread_resolve(run, text, letter != 'L' && letter != 'h', &run->spot);
    if (found == SHREAD_OUTSIDE) return ASK_OTHER;
    return found == SHREAD_FOUND ? ask_row(run->spot.row, letter) : ASK_NO;
}

static ask_answer ask(shread_run *run, ask_words asked) {
    if (asked.count == 0) return ASK_NO;
    if (asked.count == 1) return answer(asked.words[0].len != 0);
    if (asked.count == SIGN_AND_TEXT) return ask_one(run, asked.words[0], asked.words[1]);
    if (asked.count != COMPARE_WORDS) return ASK_OTHER;
    ask_kind kind = kind_of(asked.words[SIGN_WORD]);
    return kind == ASK_UNKNOWN ? ASK_OTHER : ask_two(asked.words[LEFT_WORD], kind, asked.words[RIGHT_WORD]);
}

static bool is_negated(ask_words asked) {
    if (asked.count < NEGATED_LEAST || asked.count > NEGATED_MOST || !shread_is(asked.words[0], "!")) return false;
    return asked.count != COMPARE_WORDS || kind_of(asked.words[SIGN_WORD]) == ASK_UNKNOWN;
}

void shread_ask_step(shread_run *run) {
    ask_words asked = {run->call.words + 1, run->call.count - 1u};
    bool negated = false;
    run->finished = true;
    if (shread_is(run->call.words[0], "[")) {
        if (asked.count == 0 || !shread_is(asked.words[asked.count - 1u], "]")) {
            run->not_ours = true;
            return;
        }
        asked.count--;
    }
    while (is_negated(asked)) {
        negated = !negated;
        asked = (ask_words){asked.words + 1, asked.count - 1u};
    }
    ask_answer said = ask(run, asked);
    run->not_ours = said == ASK_OTHER;
    run->exit_code = (said == ASK_YES) != negated ? 0 : 1;
}

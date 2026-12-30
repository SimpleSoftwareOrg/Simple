#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

typedef struct print_sign {
    char letter;
    const char *text;
} print_sign;

static const print_sign g_signs[] = {{'n', "\n"}, {'t', "\t"}, {'r', "\r"}, {'\\', "\\"}, {'"', "\""}};

static bool is_help(core_str_t word) {
    return shread_is(word, "--help") || shread_is(word, "--version");
}

bool shread_echo_ready(shread_run *run) {
    core_str_t word = run->call.count > 1 ? run->call.words[1] : (core_str_t){0};
    size_t index = 1;
    if (is_help(word)) return false;
    if (!shread_is_option(word)) return true;
    while (index < word.len && (word.ptr[index] == 'n' || word.ptr[index] == 'e' || word.ptr[index] == 'E')) index++;
    return index != word.len;
}

void shread_echo_step(shread_run *run) {
    size_t index = run->operands.index;
    if (index >= run->call.count) {
        shread_put_word(run, "\n");
        run->finished = true;
        return;
    }
    if (index > 1) shread_put_word(run, " ");
    shread_put(run, run->call.words[index]);
    run->operands.index++;
}

static const char *sign_of(char letter) {
    for (size_t index = 0; index < sizeof g_signs / sizeof g_signs[0]; index++) {
        if (g_signs[index].letter == letter) return g_signs[index].text;
    }
    return NULL;
}

static bool is_sign_ok(char sign, char letter) {
    return sign == '%' ? letter == 's' || letter == 'd' || letter == '%' : sign_of(letter) != NULL;
}

static size_t plain_length(core_str_t text) {
    size_t length = 0;
    while (length < text.len && text.ptr[length] != '%' && text.ptr[length] != '\\') length++;
    return length;
}

static bool format_ok(core_str_t format, bool *takes) {
    size_t index = plain_length(format);
    while (index < format.len) {
        if (index + 1u == format.len || !is_sign_ok(format.ptr[index], format.ptr[index + 1u])) return false;
        *takes = *takes || (format.ptr[index] == '%' && format.ptr[index + 1u] != '%');
        index += SHREAD_FORMAT_SIGN + plain_length(shread_behind(format, index + SHREAD_FORMAT_SIGN));
    }
    return true;
}

enum { FORMAT_WORD = 1, FIRST_VALUE_WORD };

bool shread_print_ready(shread_run *run) {
    bool takes = false;
    if (run->call.count < FIRST_VALUE_WORD || shread_begins(run->call.words[FORMAT_WORD], '-')) return false;
    run->value = run->call.words[FORMAT_WORD];
    run->operands.index = FIRST_VALUE_WORD;
    return format_ok(run->value, &takes) && (takes || run->call.count == FIRST_VALUE_WORD);
}

static bool is_number(core_str_t text) {
    uint64_t number = 0;
    if (shread_is(text, "0")) return true;
    if (shread_begins(text, '-')) text = shread_behind(text, 1);
    return !shread_begins(text, '0') && shread_number(text, &number);
}

static void put_argument(shread_run *run, char letter) {
    bool given = run->operands.index < run->call.count;
    core_str_t text = given ? run->call.words[run->operands.index] : core_str_from_cstr(letter == 'd' ? "0" : "");
    if (given) run->operands.index++;
    if (letter == 'd' && !is_number(text)) run->not_ours = true;
    shread_put(run, text);
}

static void put_sign(shread_run *run, char sign, char letter) {
    if (sign == '\\') {
        shread_put_word(run, sign_of(letter));
    } else if (letter == '%') {
        shread_put_word(run, "%");
    } else {
        put_argument(run, letter);
    }
}

void shread_print_step(shread_run *run) {
    core_str_t rest = shread_behind(run->value, run->mark);
    size_t plain = plain_length(rest);
    shread_put(run, (core_str_t){rest.ptr, plain});
    shread_spend(run, plain);
    if (plain == rest.len) {
        run->finished = run->operands.index >= run->call.count;
        run->mark = 0;
        return;
    }
    put_sign(run, rest.ptr[plain], rest.ptr[plain + 1u]);
    run->mark += plain + SHREAD_FORMAT_SIGN;
}

void shread_true_step(shread_run *run) {
    run->finished = true;
}

void shread_false_step(shread_run *run) {
    run->finished = true;
    run->exit_code = 1;
}

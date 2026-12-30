#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

enum { EXPRESSION_VALUE = 1, EXPRESSION_ARGUMENT = 2, EXPRESSION_AFTER = 3 };

typedef struct expression_work {
    const compute_job *job;
    core_str_t left;
    core_str_t name;
    uint32_t outside;
    uint32_t inside;
    uint32_t state;
    uint8_t reserved[4];
} expression_work;

bool compute_letter(char letter) {
    uint32_t byte = (unsigned char)letter;
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

uint32_t compute_digit(char letter) {
    uint32_t byte = (unsigned char)letter;
    return byte >= '0' && byte <= '9' ? byte - '0' : (uint32_t)COMPUTE_NO_DIGIT;
}

static bool expression_letter(char letter) {
    return compute_letter(letter) || letter == '_';
}

static bool expression_digit(char letter) {
    return compute_digit(letter) != COMPUTE_NO_DIGIT;
}

static char expression_next(const expression_work *work) {
    if (work->left.len == 0) return '\0';
    return work->left.ptr[0];
}

static core_str_t expression_take(expression_work *work, size_t length) {
    core_str_t taken = {.ptr = work->left.ptr, .len = length};
    work->left = (core_str_t){.ptr = work->left.ptr + length, .len = work->left.len - length};
    return taken;
}

static void expression_space(expression_work *work) {
    size_t length = 0;
    while (length < work->left.len && work->left.ptr[length] == ' ') length++;
    if (length > 0) work->left = (core_str_t){.ptr = work->left.ptr + length, .len = work->left.len - length};
}

static bool expression_refused(const expression_work *work) {
    screendoc_reason reason = {.before = "between ${ and } the writing breaks off before ", .given = work->left};
    reason.after = ". It is a path, or a function such as formatNumber(value: guests, decimals: 1). Text stands in '.";
    compute_tell_named(work->job, reason);
    return false;
}

static bool expression_put(expression_work *work, uint32_t kind, core_str_t text) {
    work->state = EXPRESSION_AFTER;
    compute_node *node = compute_add(work->job, work->inside, work->name);
    if (node == NULL) return false;
    node->text = text;
    node->kind = kind;
    return true;
}

static bool expression_text(expression_work *work) {
    char quote = expression_next(work);
    size_t length = 1;
    while (length < work->left.len && work->left.ptr[length] != quote && work->left.ptr[length] != '\\') length++;
    if (length == work->left.len || work->left.ptr[length] != quote) {
        compute_tell(work->job, "a text between ${ and } has no end, or holds a \\. Write such a text as JSON.");
        return false;
    }
    core_str_t taken = expression_take(work, length + 1);
    return expression_put(work, COMPUTE_NODE_TEXT, (core_str_t){.ptr = taken.ptr + 1, .len = length - 1});
}

static bool expression_number(expression_work *work) {
    size_t length = 1;
    while (length < work->left.len && (expression_digit(work->left.ptr[length]) || work->left.ptr[length] == '.')) length++;
    return expression_put(work, COMPUTE_NODE_NUMBER, expression_take(work, length));
}

static bool expression_path(expression_work *work, core_str_t word) {
    bool alone = work->inside == work->outside;
    if (!alone && word.ptr[0] == '/' && !screendoc_page_fact(word)) {
        screendoc_reason reason = {.before = "the path ", .given = word};
        reason.after = " starts at the top. In a function between ${ and } it is not found; write this function as JSON.";
        compute_tell_named(work->job, reason);
        return false;
    }
    return expression_put(work, COMPUTE_NODE_PATH, word);
}

static bool expression_signed(char letter) {
    return expression_letter(letter) || expression_digit(letter) || letter == '/';
}

static bool expression_call(expression_work *work, core_str_t word) {
    const compute_function *function = compute_function_named(word);
    if (function == NULL || function == compute_functions) {
        compute_tell_named(work->job, (screendoc_reason){.before = "between ${ and } there is no function ", .given = word, .after = ". Possible: ",
                                                         .names = compute_names_functions(work->job)});
        return false;
    }
    uint32_t place = work->job->work->count;
    if (!expression_put(work, COMPUTE_NODE_CALL, word)) return false;
    work->job->work->nodes[place].function = function;
    work->inside = place;
    work->left = (core_str_t){.ptr = work->left.ptr + 1, .len = work->left.len - 1};
    work->state = EXPRESSION_ARGUMENT;
    return true;
}

static bool expression_word(expression_work *work) {
    size_t length = 0;
    while (length < work->left.len && expression_signed(work->left.ptr[length])) length++;
    if (length == 0) return expression_refused(work);
    core_str_t word = expression_take(work, length);
    if (core_str_eq(word, core_str_from_cstr("true")) || core_str_eq(word, core_str_from_cstr("false"))) {
        return expression_put(work, COMPUTE_NODE_SWITCH, word);
    }
    expression_space(work);
    return expression_next(work) == '(' ? expression_call(work, word) : expression_path(work, word);
}

static bool expression_value(expression_work *work) {
    char next = expression_next(work);
    if (next == '\'' || next == '"') return expression_text(work);
    if (next == '-' || expression_digit(next)) return expression_number(work);
    return expression_word(work);
}

static bool expression_argument(expression_work *work) {
    size_t length = 0;
    if (expression_next(work) == ')') {
        work->left = (core_str_t){.ptr = work->left.ptr + 1, .len = work->left.len - 1};
        work->inside = work->job->work->nodes[work->inside].parent;
        work->state = EXPRESSION_AFTER;
        return true;
    }
    while (length < work->left.len && expression_letter(work->left.ptr[length])) length++;
    if (length == 0) return expression_refused(work);
    work->name = expression_take(work, length);
    expression_space(work);
    if (expression_next(work) != ':') return expression_refused(work);
    work->left = (core_str_t){.ptr = work->left.ptr + 1, .len = work->left.len - 1};
    work->state = EXPRESSION_VALUE;
    return true;
}

static bool expression_after(expression_work *work) {
    char next = expression_next(work);
    if (work->inside == work->outside || (next != ',' && next != ')')) return expression_refused(work);
    if (next == ',') work->left = (core_str_t){.ptr = work->left.ptr + 1, .len = work->left.len - 1};
    work->state = EXPRESSION_ARGUMENT;
    return true;
}

static bool expression_step(expression_work *work) {
    if (work->state == EXPRESSION_VALUE) return expression_value(work);
    return work->state == EXPRESSION_ARGUMENT ? expression_argument(work) : expression_after(work);
}

bool compute_expression(const compute_job *job, core_str_t text, uint32_t parent) {
    expression_work work = {
        .job = job, .left = text, .name = core_str_from_cstr("value"), .outside = parent, .inside = parent, .state = EXPRESSION_VALUE};
    expression_space(&work);
    while (work.left.len > 0) {
        if (!expression_step(&work)) return false;
        expression_space(&work);
    }
    return (work.state == EXPRESSION_AFTER && work.inside == parent) || expression_refused(&work);
}

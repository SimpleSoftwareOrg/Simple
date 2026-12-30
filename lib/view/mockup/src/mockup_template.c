#include "lib/view/mockup/src/mockup_internal.h"

enum { TEMPLATE_DEEPEST = 16, TEMPLATE_FIRST_WIDE = 0x80, ESCAPED_SIGN_BYTES = sizeof "\\'" - 1 };

typedef struct template_text {
    mockup_work *work;
    core_buf_t *words;
    core_str_t text;
    size_t next;
    uint32_t open;
    uint8_t reserved[4];
} template_text;

static core_str_t template_rest(const template_text *here) {
    return (core_str_t){.ptr = here->text.ptr + here->next, .len = here->text.len - here->next};
}

static bool template_at(const template_text *here, const char *mark) {
    return core_str_starts_with(template_rest(here), mockup_str(mark));
}

static bool template_copy(template_text *here, size_t count) {
    core_buf_put(here->words, here->text.ptr + here->next, count);
    here->next += count;
    return true;
}

static bool template_enter(template_text *here) {
    here->open++;
    return here->open <= TEMPLATE_DEEPEST && template_copy(here, sizeof "${" - 1);
}

static bool template_plain(template_text *here) {
    if (template_at(here, "\\${")) return template_copy(here, sizeof "\\${" - 1);
    if (template_at(here, "${")) return template_enter(here);
    return template_copy(here, 1);
}

static bool template_quoted(template_text *here) {
    core_str_t rest = template_rest(here);
    size_t end = 1;
    while (end < rest.len && rest.ptr[end] != rest.ptr[0]) end += rest.ptr[end] == '\\' ? ESCAPED_SIGN_BYTES : 1;
    return end < rest.len && template_copy(here, end + 1);
}

static bool template_is_digit(char sign) {
    unsigned char byte = (unsigned char)sign;
    return byte >= '0' && byte <= '9';
}

static bool template_is_letter(char sign) {
    unsigned char byte = (unsigned char)sign;
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte >= TEMPLATE_FIRST_WIDE;
}

static bool template_is_word(char sign) {
    bool joins = sign == '_' || sign == '/' || sign == '.' || sign == '-' || sign == '@';
    return joins || template_is_letter(sign) || template_is_digit(sign);
}

static core_str_t template_word(const template_text *here) {
    core_str_t word = template_rest(here);
    size_t size = 0;
    while (size < word.len && template_is_word(word.ptr[size])) size++;
    word.len = size;
    return word;
}

static char template_after(const template_text *here, size_t size) {
    core_str_t rest = template_rest(here);
    size_t place = size;
    while (place < rest.len && rest.ptr[place] == ' ') place++;
    if (place < rest.len) return rest.ptr[place];
    return '\0';
}

static bool template_is_number(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        char sign = word.ptr[index];
        if (!template_is_digit(sign) && sign != '-' && sign != '.' && sign != 'e' && sign != 'E') return false;
    }
    return true;
}

static bool template_path(template_text *here, core_str_t word) {
    const mockup_page *page = &here->work->room->page;
    bool whole = word.ptr[0] == '/';
    if (core_str_find(word, mockup_str("@")) != CORE_NPOS) return false;
    if (whole || !page->nodes[here->work->self].in_list) {
        core_buf_put_str(here->words, mockup_str("/m"));
        core_buf_put_u64(here->words, here->work->variant);
        if (!whole) core_buf_put_char(here->words, '/');
    }
    if (whole && word.len == 1) here->next++;
    return (whole && word.len == 1) || template_copy(here, word.len);
}

static bool template_is_constant(core_str_t word) {
    return mockup_is(word, "true") || mockup_is(word, "false") || mockup_is(word, "null");
}

static bool template_name(template_text *here) {
    core_str_t word = template_word(here);
    char after = template_after(here, word.len);
    if (word.len == 0) return false;
    if (after == '(') return mockup_computes(word) && !mockup_is(word, "formatString") && template_copy(here, word.len);
    if (after == ':' || template_is_constant(word)) return template_copy(here, word.len);
    if (template_is_digit(word.ptr[0]) || word.ptr[0] == '-') return template_is_number(word) && template_copy(here, word.len);
    return template_path(here, word);
}

static bool template_inside(template_text *here) {
    char sign = here->text.ptr[here->next];
    if (sign == '\'' || sign == '"') return template_quoted(here);
    if (template_at(here, "${")) return template_enter(here);
    if (sign == '}') {
        here->open--;
        return template_copy(here, 1);
    }
    if (sign == ' ' || sign == '(' || sign == ')' || sign == ',' || sign == ':') return template_copy(here, 1);
    return template_name(here);
}

bool mockup_put_template(mockup_work *work, const json_value_t *value) {
    template_text here = {.work = work, .words = &work->room->words};
    bool good = true;
    if (!json_get_str(value, &here.text)) return mockup_refuse(work, mockup_str("formatString"), "needs its value written out as one text");
    CORE_BUF_START(here.words, work->room->words_bytes);
    while (good && here.next < here.text.len) good = here.open == 0 ? template_plain(&here) : template_inside(&here);
    if (!good || here.open != 0 || core_buf_overflow(here.words)) {
        return mockup_refuse(work, mockup_str("formatString"), "has a ${ that is not closed, or holds what a mockup cannot have");
    }
    json_w_string(&work->room->writer, core_buf_str(here.words));
    return true;
}

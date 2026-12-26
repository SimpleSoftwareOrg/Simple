#include <stdio.h>
#include <string.h>

#include "tools/layoutpage/layoutpage.h"

static layoutpage main_page;
static char main_line[LAYOUTPAGE_LINE_MAX + 2];
static char main_answer[LAYOUTPAGE_ANSWER_MAX];

static bool say(layoutpage_rc result) {
    static const char *const reasons[] = {
        "", "layoutpage: the change was refused\n", "layoutpage: a line is no change of this page\n", "layoutpage: the page cannot be drawn\n"};
    return fputs(reasons[result], stderr) != EOF && result != LAYOUTPAGE_BROKEN;
}

static bool write_answer(layoutpage_rc result, const core_buf_t *answer) {
    core_str_t text = core_buf_str(answer);
    if (!say(result)) return false;
    return fwrite(text.ptr, 1, text.len, stdout) == text.len && fflush(stdout) == 0;
}

static core_str_t read_line(void) {
    size_t length = strcspn(main_line, "\n");
    int sign = main_line[length];
    while (sign != '\n' && sign != EOF) sign = getc(stdin);
    return (core_str_t){.ptr = main_line, .len = length};
}

int main(void) {
    core_buf_t answer;
    bool good = core_buf_init(&answer, main_answer, sizeof main_answer) && write_answer(layoutpage_begin(&main_page, &answer), &answer);
    while (good && fgets(main_line, sizeof main_line, stdin) != NULL) {
        core_str_t line = read_line();
        good = core_buf_init(&answer, main_answer, sizeof main_answer) && write_answer(layoutpage_line(&main_page, line, &answer), &answer);
    }
    return good && ferror(stdin) == 0 ? 0 : 1;
}

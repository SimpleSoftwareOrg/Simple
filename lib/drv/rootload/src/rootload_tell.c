#include <unistd.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { TELL_LINE_BYTES = ROOTLOAD_SENTENCE_BYTES + 128 };

static char bytes[TELL_LINE_BYTES];

static void write_line(int into, core_buf_t *line) {
    core_str_t text;
    ssize_t wrote;
    core_buf_put_char(line, '\n');
    text = core_buf_str(line);
    wrote = write(into, text.ptr, text.len);
    (void)wrote;
}

void rootload_tell_refusal(const char *program, core_str_t before, const char *sentence) {
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr(program));
    core_buf_put_str(&line, core_str_from_cstr(": "));
    core_buf_put_str(&line, before);
    core_buf_put_str(&line, core_str_from_cstr(sentence));
    write_line(STDERR_FILENO, &line);
}

void rootload_tell_loaded(const char *program, const rootload *load) {
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr(program));
    core_buf_put_str(&line, core_str_from_cstr(": order "));
    core_buf_put_u64(&line, load->order.number);
    core_buf_put_str(&line, core_str_from_cstr(", application "));
    core_buf_put_str(&line, core_str_from_cstr(load->label));
    write_line(STDOUT_FILENO, &line);
}

void rootload_tell_left(const char *program, const rootload_trace *trace) {
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr(program));
    core_buf_put_str(&line, core_str_from_cstr(": the application file before stays loaded, an address of it is left in: "));
    core_buf_put_str(&line, core_str_from_cstr(trace->name));
    core_buf_put_str(&line, core_str_from_cstr(", at "));
    core_buf_put_u64(&line, trace->place);
    if (trace->room < ROOTLOAD_ROOMS) {
        core_buf_put_str(&line, core_str_from_cstr(" of room "));
        core_buf_put_u64(&line, trace->room);
    }
    core_buf_put_str(&line, core_str_from_cstr("; it points to byte "));
    core_buf_put_u64(&line, trace->into);
    core_buf_put_str(&line, core_str_from_cstr(" of the file"));
    write_line(STDERR_FILENO, &line);
}

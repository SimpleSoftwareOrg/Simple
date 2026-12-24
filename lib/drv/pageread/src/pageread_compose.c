#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/pageread/src/pageread_internal.h"

static void pageread_put_name(core_buf_t *line, core_str_t name) {
    core_buf_put_str(line, core_str_from_cstr(" [\""));
    for (size_t index = 0u; index < name.len; index++) {
        if (name.ptr[index] == '"' || name.ptr[index] == '\\') {
            core_buf_put_char(line, '\\');
        }
        core_buf_put_char(line, name.ptr[index]);
    }
    core_buf_put_str(line, core_str_from_cstr("\"]"));
}

static void pageread_put_place(core_buf_t *line, const pageread_request *request) {
    if (request->link_host.len > 0u) {
        core_buf_put_str(line, core_str_from_cstr(" links"));
    }
    if ((request->fixed.flags & PAGEREAD_FLAG_AT) != 0u) {
        core_buf_put_str(line, core_str_from_cstr(" at "));
        core_buf_put_u64(line, request->fixed.at_x);
        core_buf_put_char(line, ' ');
        core_buf_put_u64(line, request->fixed.at_y);
    }
}

size_t pageread_compose(const pageread_request *request, uint32_t number, char *line) {
    core_buf_t out;
    uint8_t kind = request->fixed.kind;
    (void)core_buf_init(&out, line, PAGEREAD_QUESTION_CAP);
    core_buf_put_str(&out, core_str_from_cstr("read "));
    core_buf_put_u64(&out, number);
    if (kind == PAGEREAD_KIND_READY || kind == PAGEREAD_KIND_EQUAL) {
        pageread_put_name(&out, request->name);
    }
    if (kind == PAGEREAD_KIND_LOCATE) {
        pageread_put_place(&out, request);
    }
    core_buf_put_char(&out, '\n');
    return core_buf_len(&out);
}

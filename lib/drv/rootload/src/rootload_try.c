#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { TRY_MODE = 0600, TRY_BYTES = 48 };

static const char TRY_FILE[] = "application.try";
static char text[TRY_BYTES];

static bool try_read(core_str_t line, const rootanswer *answer, uint64_t *tried) {
    core_str_t digits;
    core_str_t rest = line;
    uint64_t number = 0;
    if (!core_str_split_once(rest, core_str_from_cstr(" "), &digits, &rest) || !core_parse_u64(digits, &number)) return false;
    if (!core_str_split_once(rest, core_str_from_cstr("\n"), &digits, &rest)) return false;
    return core_parse_u64(digits, tried) && number == answer->number && rest.len == 0;
}

void rootload_try_load(rootload_next *next, const ports_kfs_t *data) {
    size_t length = 0;
    uint64_t tried = 0;
    if (!rootload_answer_is_open(&next->answer)) return;
    if (data->ops->read_all(data->ctx, core_str_from_cstr(TRY_FILE), text, sizeof text, &length) != PORTS_KFS_OK) return;
    if (try_read((core_str_t){text, length}, &next->answer, &tried)) next->answer.tries = tried;
}

bool rootload_try_begin(rootload_next *next, const ports_kfs_t *data) {
    core_buf_t line;
    core_str_t whole;
    if (!rootload_answer_keep(next, data) || !core_buf_init(&line, text, sizeof text)) return false;
    core_buf_put_u64(&line, next->answer.number);
    core_buf_put_str(&line, core_str_from_cstr(" "));
    core_buf_put_u64(&line, next->answer.tries + 1u);
    core_buf_put_str(&line, core_str_from_cstr("\n"));
    whole = core_buf_str(&line);
    next->counted = data->ops->replace(data->ctx, core_str_from_cstr(TRY_FILE), whole.ptr, whole.len, TRY_MODE) == PORTS_KFS_OK;
    return next->counted;
}

bool rootload_try_back(rootload_next *next, const ports_kfs_t *data) {
    if (!next->counted || !rootload_answer_is_open(&next->answer)) return true;
    next->counted = false;
    return data->ops->remove(data->ctx, core_str_from_cstr(TRY_FILE)) == PORTS_KFS_OK;
}

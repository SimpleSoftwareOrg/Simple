#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { FILE_MODE = 0600, TEXT_BYTES = 64 };

static const char EARLY_FILE[] = "application.early";
static const char SPACE[] = " ";
static const char LINE_END[] = "\n";
static char text[TEXT_BYTES];

typedef struct ends {
    uint64_t older;
    uint64_t newer;
} ends;

static bool number_until(core_str_t *rest, const char *end, uint64_t *number) {
    core_str_t digits;
    return core_str_split_once(*rest, core_str_from_cstr(end), &digits, rest) && core_parse_u64(digits, number);
}

static ends ends_before(const ports_kfs_t *data) {
    ends before = {.older = 0, .newer = 0};
    size_t length = 0;
    core_str_t rest;
    if (data->ops->read_all(data->ctx, core_str_from_cstr(EARLY_FILE), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return before;
    rest = (core_str_t){text, length};
    if (number_until(&rest, SPACE, &before.older) && number_until(&rest, LINE_END, &before.newer)) return before;
    return (ends){.older = 0, .newer = 0};
}

static bool is_written(const ports_kfs_t *data, const ends *now) {
    core_buf_t line;
    core_str_t whole;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    core_buf_put_u64(&line, now->older);
    core_buf_put_str(&line, core_str_from_cstr(SPACE));
    core_buf_put_u64(&line, now->newer);
    core_buf_put_str(&line, core_str_from_cstr(LINE_END));
    whole = core_buf_str(&line);
    return data->ops->replace(data->ctx, core_str_from_cstr(EARLY_FILE), (ports_bytes_t){whole.ptr, whole.len}, FILE_MODE) == PORTS_KFS_OK;
}

bool rootload_may_end_early(const ports_kfs_t *data, uint64_t now_s) {
    const ends before = ends_before(data);
    const ends now = {.older = before.newer, .newer = now_s};
    if (before.older > 0 && before.older + ROOTLOAD_EARLY_WITHIN_S > now_s) return false;
    return is_written(data, &now);
}

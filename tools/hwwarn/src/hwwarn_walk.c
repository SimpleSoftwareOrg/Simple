#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/hwmeter/hwname.h"
#include "tools/hwwarn/src/hwwarn_parts.h"

enum { BACK_MS = 7 * HWWARN_HOUR_MS + HWWARN_DAY_MS };

static hwwarn_code read_file(hwwarn *warn, core_str_t name) {
    size_t size = 0;
    core_str_t rest;
    ports_kfs_err_t read = warn->folder.ops->read_all(warn->folder.ctx, name, (ports_room_t){warn->text, sizeof warn->text}, &size);
    if (read == PORTS_KFS_E_NOT_FOUND) return HWWARN_DONE;
    if (read != PORTS_KFS_OK) return HWWARN_INPUT;
    rest = (core_str_t){warn->text, size};
    while (rest.len > 0) hwwarn_follow(warn, hwwarn_next_line(&rest));
    return HWWARN_DONE;
}

static hwwarn_code read_page(hwwarn *warn, uint32_t count) {
    hwwarn_code code = HWWARN_DONE;
    for (uint32_t index = 0; index < count && code == HWWARN_DONE; index++) {
        core_str_t name = {warn->entry[index].name, warn->entry[index].name_len};
        int64_t began_ms = 0;
        if (hwname_read(name, HWNAME_MINUTES, &began_ms)) code = read_file(warn, name);
    }
    return code;
}

static core_str_t begin_after(const hwwarn *warn, core_buf_t *into) {
    int64_t begin_ms = warn->now_ms > BACK_MS ? (int64_t)(warn->now_ms - BACK_MS) : 0;
    return hwname_write(into, HWNAME_MINUTES, begin_ms) ? core_buf_str(into) : hwname_prefix(HWNAME_MINUTES);
}

hwwarn_code hwwarn_walk(hwwarn *warn) {
    char last[PORTS_KFS_NAME_MAX + 1];
    core_buf_t first;
    core_str_t after;
    hwwarn_code code = HWWARN_DONE;
    uint32_t count = 0;
    bool more = true;
    (void)core_buf_init(&first, last, sizeof last);
    after = begin_after(warn, &first);
    while (more && code == HWWARN_DONE) {
        ports_kfs_err_t listed = warn->folder.ops->list(warn->folder.ctx, after, (ports_kfs_page_t){warn->entry, HWWARN_PAGE, &count, &more});
        if (listed != PORTS_KFS_OK || count == 0) return listed == PORTS_KFS_OK ? HWWARN_DONE : HWWARN_INPUT;
        code = read_page(warn, count);
        after = (core_str_t){last, warn->entry[count - 1].name_len};
        memcpy(last, warn->entry[count - 1].name, after.len);
        if (!core_str_starts_with(after, hwname_prefix(HWNAME_MINUTES))) return code;
    }
    return code;
}

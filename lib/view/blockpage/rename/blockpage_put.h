#ifndef LIB_VIEW_BLOCKPAGE_RENAME_BLOCKPAGE_PUT_H
#define LIB_VIEW_BLOCKPAGE_RENAME_BLOCKPAGE_PUT_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

typedef struct blockpage_put_list {
    core_str_t key;
    core_str_t part;
    core_str_t source;
} blockpage_put_list;

void blockpage_list_name(core_buf_t *out, core_str_t key, core_str_t source, bool first);
void blockpage_go(core_buf_t *out, const char *name, core_str_t address);
void blockpage_next(core_buf_t *out);
void blockpage_put_around(core_buf_t *out, const blockpage_put_list *list, bool head);
void blockpage_put_weight(core_buf_t *out, const json_value_t *part);
__attribute__((warn_unused_result)) bool blockpage_put_child(core_str_t key);

#endif

#ifndef LIB_FMT_DESKSITE_SRC_DESKSITE_INTERNAL_H
#define LIB_FMT_DESKSITE_SRC_DESKSITE_INTERNAL_H

#include "lib/fmt/desksite/desksite.h"

typedef enum desksite_record {
    DESKSITE_RECORD_HEADER = 0,
    DESKSITE_RECORD_HOST,
    DESKSITE_RECORD_REFUSE,
    DESKSITE_RECORD_PATH,
    DESKSITE_RECORD_NEVER,
    DESKSITE_RECORD_FORBIDDEN,
    DESKSITE_RECORD_UNTARGETED,
    DESKSITE_RECORD_FORM,
    DESKSITE_RECORD_COUNT
} desksite_record;

__attribute__((warn_unused_result)) bool desksite_take_word(core_str_t *rest, core_str_t *word);
__attribute__((warn_unused_result)) bool desksite_take_quoted(core_str_t *rest, core_str_t *inner);
__attribute__((warn_unused_result)) bool desksite_find_word(const char *const *table, size_t count, core_str_t word, size_t *found);

__attribute__((warn_unused_result)) desksite_rc desksite_read_record(desksite_t *site, size_t record, core_str_t rest);

__attribute__((warn_unused_result)) core_str_t desksite_host_str(const desksite_host_t *host);
__attribute__((warn_unused_result)) core_str_t desksite_path_str(const desksite_path_t *path);
__attribute__((warn_unused_result)) core_str_t desksite_text_str(const desksite_text_t *text);
__attribute__((warn_unused_result)) bool desksite_host_covers(core_str_t pattern, core_str_t host);
__attribute__((warn_unused_result)) bool desksite_name_listed(const desksite_text_t *list, uint32_t count, core_str_t name);
__attribute__((warn_unused_result)) bool desksite_path_is_normal(core_str_t path);
__attribute__((warn_unused_result)) bool desksite_path_meets_never(core_str_t path, core_str_t never);
__attribute__((warn_unused_result)) bool desksite_path_holds_never(const desksite_t *site, core_str_t path);
__attribute__((warn_unused_result)) desksite_rc desksite_check_whole(const desksite_t *site);

#endif

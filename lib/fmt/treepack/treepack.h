#ifndef LIB_FMT_TREEPACK_TREEPACK_H
#define LIB_FMT_TREEPACK_TREEPACK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"

enum {
    TREEPACK_VERSION = 1,
    TREEPACK_HEAD_BYTES = 74,
    TREEPACK_ROW_MOST = 298,
    TREEPACK_END_BYTES = 3
};

typedef enum treepack_form {
    TREEPACK_WHOLE = 1,
    TREEPACK_DIFFERENCE
} treepack_form;

typedef enum treepack_fault {
    TREEPACK_FINE = 0,
    TREEPACK_UNKNOWN_FORM,
    TREEPACK_CUT_OFF,
    TREEPACK_BYTES_AFTER_END,
    TREEPACK_BAD_ROW,
    TREEPACK_OTHER_BASE,
    TREEPACK_OTHER_RESULT,
    TREEPACK_NOT_SOUND,
    TREEPACK_NO_ROOM,
    TREEPACK_NO_HASH
} treepack_fault;

typedef struct treepack_head {
    uint8_t result[TREEROWS_DIGEST_BYTES];
    uint8_t base[TREEROWS_DIGEST_BYTES];
    treepack_form form;
} treepack_head;

typedef struct treepack_room {
    treerows_row *rows;
    char *paths;
    uint32_t row_room;
    uint32_t path_room;
    char path[TREEROWS_PATH_ROOM];
} treepack_room;

typedef struct treepack_store {
    void *context;
    bool (*has)(void *context, const uint8_t content[TREEROWS_DIGEST_BYTES]);
} treepack_store;

typedef struct treepack_list {
    uint32_t *rows;
    uint32_t room;
    uint32_t count;
} treepack_list;

__attribute__((warn_unused_result)) treepack_fault treepack_write_whole(core_buf_t *into, const treerows_view *tree);
__attribute__((warn_unused_result)) treepack_fault treepack_write_difference(core_buf_t *into, const treerows_view *base, const treerows_view *tree);
__attribute__((warn_unused_result)) treepack_fault treepack_head_read(core_str_t bytes, treepack_head *head);
__attribute__((warn_unused_result)) treepack_fault treepack_apply(core_str_t bytes, const treerows_base *base, treepack_room *room, treerows_base *result);
__attribute__((warn_unused_result)) bool treepack_missing(const treerows_base *tree, const treepack_store *store, treepack_list *list);

#endif

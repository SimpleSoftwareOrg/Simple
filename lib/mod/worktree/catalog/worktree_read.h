#ifndef LIB_MOD_WORKTREE_CATALOG_WORKTREE_READ_H
#define LIB_MOD_WORKTREE_CATALOG_WORKTREE_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/worktree/catalog/worktree_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { WORKTREE_PARTS_MOST = 4 };

enum { WORKTREE_OPENED_FOLDERS = 0, WORKTREE_OPENED_LIMIT = 1 };

enum { WORKTREE_SCOPE_FOLDERS = 0 };

enum { WORKTREE_EDITED_PATH = 0, WORKTREE_EDITED_TEXT = 1 };

enum { WORKTREE_ROW_PATH = 0, WORKTREE_ROW_KEY = 1, WORKTREE_ROW_OLD = 2, WORKTREE_ROW_NEW = 3 };

enum { WORKTREE_FITTED_PATHS = 0 };

enum { WORKTREE_CALLED_TEXT = 0 };

enum { WORKTREE_DONE_MESSAGE = 0, WORKTREE_DONE_FOLDERS = 1 };

enum { WORKTREE_OFFERED_REASON = 0 };

typedef struct worktree_texts {
    ev_bytes parts[WORKTREE_PARTS_MOST];
} worktree_texts;

__attribute__((warn_unused_result)) bool worktree_texts_read(const ev_entry *entry, const unsigned char *payload, uint32_t bytes, worktree_texts *texts);
__attribute__((warn_unused_result)) bool worktree_path_holds(ev_bytes path);
__attribute__((warn_unused_result)) bool worktree_path_next(ev_bytes *list, ev_bytes *path);
__attribute__((warn_unused_result)) bool worktree_paths_hold(ev_bytes list, uint32_t count);
__attribute__((warn_unused_result)) bool worktree_command_is_cut(const worktree_called *called);
__attribute__((warn_unused_result)) bool worktree_call_began(const worktree_called *called, int64_t written_us, int64_t *began_us);
__attribute__((warn_unused_result)) bool worktree_record_holds(const ev_entry *entry, const unsigned char *payload, uint32_t bytes);

#endif

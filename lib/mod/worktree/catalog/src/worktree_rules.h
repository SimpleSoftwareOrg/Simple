#ifndef LIB_MOD_WORKTREE_CATALOG_SRC_WORKTREE_RULES_H
#define LIB_MOD_WORKTREE_CATALOG_SRC_WORKTREE_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/worktree/catalog/worktree_read.h"

__attribute__((warn_unused_result)) bool worktree_is_there(const uint8_t digest[WORKTREE_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool worktree_edited_holds(const unsigned char *payload, const worktree_texts *texts);
__attribute__((warn_unused_result)) bool worktree_row_said_holds(const unsigned char *payload, const worktree_texts *texts);
__attribute__((warn_unused_result)) bool worktree_moved_holds(const unsigned char *payload, const worktree_texts *texts);
__attribute__((warn_unused_result)) bool worktree_edit_judged_holds(const unsigned char *payload, const worktree_texts *texts);
__attribute__((warn_unused_result)) bool worktree_fitted_holds(const unsigned char *payload, const worktree_texts *texts);

#endif

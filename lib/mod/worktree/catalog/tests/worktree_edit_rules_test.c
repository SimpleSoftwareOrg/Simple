#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 62000 };

typedef struct rule_case {
    const char *name;
    bool want;
    const ev_entry *entry;
    const void *fixed;
    const char *tail;
} rule_case;

static unsigned char payload[ROOM];

static char long_text[ROOM] = "a/b";

static const rule_case edited_cases[] = {
    {"a new file, not the last piece", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "a/btext"},
    {"the last piece has the digest of the tree", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .digest = {1}, .path_bytes = 3, .text_bytes = 4,
         .piece = 1, .last = 1, .mode = 1, .made_by = 1}, "a/btext"},
    {"last without a digest", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .last = 1, .mode = 1, .made_by = 1}, "a/btext"},
    {"a digest that is not on the last piece", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .digest = {1}, .path_bytes = 3, .text_bytes = 4,
         .piece = 1, .mode = 1, .made_by = 1}, "a/btext"},
    {"a digest is seen in its last byte", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {[31] = 1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "a/btext"},
    {"a file is there and has no digest", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .path_bytes = 3, .text_bytes = 4, .piece = 1, .mode = 1,
         .made_by = 1}, "a/btext"},
    {"a file was there and had no digest", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .mode_before = 1, .made_by = 1}, "a/btext"},
    {"a digest of a file that was not there", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .text_bytes = 4,
         .piece = 1, .mode = 1, .made_by = 1}, "a/btext"},
    {"changed from plain to executable", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 2,
         .mode_before = 1, .made_by = 1}, "a/btext"},
    {"a path with an empty part", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "a//text"},
    {"a path that goes up", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "../text"},
    {"a deleted file", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 4, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1, .made_by = 1}, "a/b"},
    {"a deleted file with a digest", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1,
         .made_by = 1}, "a/b"},
    {"a deleted file with a size", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 4, .size = 1, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1,
         .made_by = 1}, "a/b"},
};

static const rule_case gone_twice_cases[] = {
    {"neither before nor after, made by 1, as_version 0", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 1}, "a/b"},
    {"neither before nor after, made by 1, as_version 1", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 1, .as_version = 1}, "a/b"},
    {"neither before nor after, made by 2, as_version 0", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 2}, "a/b"},
    {"neither before nor after, made by 2, as_version 1", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 2, .as_version = 1}, "a/b"},
    {"neither before nor after, made by 3, as_version 0", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 3}, "a/b"},
    {"neither before nor after, made by 3, as_version 1", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 3, .as_version = 1}, "a/b"},
    {"neither before nor after, made by 4, as_version 0", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 4}, "a/b"},
    {"neither before nor after, made by 4, as_version 1", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .path_bytes = 3, .piece = 1, .made_by = 4, .as_version = 1}, "a/b"},
    {"a take-over is edit 1", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 4, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1, .made_by = 4}, "a/b"},
    {"a take-over in edit 2", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1, .made_by = 4}, "a/b"},
    {"a move in edit 2", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 1, .made_by = 3}, "a/b"},
};

static const rule_case text_cases[] = {
    {"a text that is longer than what was added", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 3, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "a/btext"},
    {"a text that is shorter than what was added", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 5, .size = 5, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1}, "a/btext"},
    {"a small text that lies in a blob", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .blob = {1}, .path_bytes = 3, .piece = 1, .mode = 1,
         .made_by = 1}, "a/btext"},
    {"a text and a blob", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .blob = {1}, .path_bytes = 3, .text_bytes = 4,
         .piece = 1, .mode = 1, .made_by = 1}, "a/btext"},
    {"a secret was found and nothing is kept", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1, .made_by = 1,
         .taken_out = 1}, "a/btext"},
    {"a secret was found and the text is there", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .path_bytes = 3, .text_bytes = 4, .piece = 1,
         .mode = 1, .made_by = 1, .taken_out = 1}, "a/btext"},
    {"a secret was found and a blob is named", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 4, .size = 4, .after = {1}, .blob = {1}, .path_bytes = 3, .piece = 1, .mode = 1,
         .made_by = 1, .taken_out = 1}, "a/btext"},
    {"a secret in a large file", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61441, .size = 61441, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1,
         .made_by = 1, .taken_out = 1}, "a/btext"},
    {"61441 new bytes lie in a blob", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61441, .size = 61441, .after = {1}, .blob = {1}, .path_bytes = 3, .piece = 1,
         .mode = 1, .made_by = 1}, "a/b"},
    {"61441 new bytes lie nowhere", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61441, .size = 61441, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1,
         .made_by = 1}, "a/b"},
    {"61440 new bytes stand in the text and in no blob", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61440, .size = 61440, .after = {1}, .blob = {1}, .path_bytes = 3, .piece = 1,
         .mode = 1, .made_by = 1}, "a/b"},
    {"the new bytes end where the file ends", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .place = 5, .added = 61441, .size = 61446, .before = {1}, .after = {1}, .blob = {1},
         .path_bytes = 3, .piece = 1, .mode = 1, .mode_before = 1, .made_by = 1}, "a/b"},
    {"the new bytes end behind the file", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .place = 5, .added = 61441, .size = 61445, .before = {1}, .after = {1}, .blob = {1},
         .path_bytes = 3, .piece = 1, .mode = 1, .mode_before = 1, .made_by = 1}, "a/b"},
    {"another repository has no size", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 4, .made_by = 1}, "a/b"},
    {"another repository with a size", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .size = 1, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 4, .made_by = 1}, "a/b"},
    {"61440 new bytes stand in the text", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61440, .size = 61440, .after = {1}, .path_bytes = 3, .text_bytes = 61440,
         .piece = 1, .mode = 1, .made_by = 1}, long_text},
    {"61440 bytes of text for 61441 new ones", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .added = 61441, .size = 61441, .after = {1}, .blob = {1}, .path_bytes = 3,
         .text_bytes = 61440, .piece = 1, .mode = 1, .made_by = 1}, long_text},
};

static const rule_case row_cases[] = {
    {"a line at the end", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 1, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a line at the end with a key", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 1,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a line at the end with an old text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 1,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a line at the end without a text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 1, .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a row of a list", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 2,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a row of a list without its list", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 2, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a row of a list with an old text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1,
         .kind = 2, .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a row of a list without a text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .piece = 1, .kind = 2, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a swap", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a swap without the old text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a swap without the new text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .piece = 1, .kind = 3, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a swap with a key", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1,
         .kind = 3, .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a dropped line", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .piece = 1, .kind = 4, .state = 1, .code = 1},
         "a/bkeyoldnew"},
    {"a dropped row of a list", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .old_bytes = 3, .piece = 1, .kind = 4,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a dropped line with a new text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 4,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a dropped line without the old text", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 4, .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"the last piece has the digest of the tree", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .last = 1,
         .kind = 1, .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a last row without a digest", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .last = 1, .kind = 1, .state = 1,
         .code = 1}, "a/bkeyoldnew"},
    {"a digest that is not on the last row", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 1,
         .state = 1, .code = 1}, "a/bkeyoldnew"},
    {"a table with no good path", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 1, .state = 1, .code = 1},
         "/abnew"},
};

static const rule_case row_state_cases[] = {
    {"a row of a take-over was not asked", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 1}, "a/boldnew"},
    {"a row that is said and is there already", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 1, .code = 2}, "a/boldnew"},
    {"a row said again and there already", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 4, .code = 2}, "a/boldnew"},
    {"a row that is there already, in a move", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 4, .code = 2}, "a/boldnew"},
    {"there already with half of its texts", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .piece = 1, .kind = 3, .state = 4, .code = 2},
         "a/boldnew"},
    {"there already, but it changed something", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 4, .code = 1}, "a/boldnew"},
    {"there already, but no place was found", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 4, .code = 3}, "a/boldnew"},
    {"a row that is taken back", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 2}, "a/boldnew"},
    {"a row that is taken back with its texts", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 2}, "a/boldnew"},
    {"a lost row", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 3, .code = 3}, "a/boldnew"},
    {"a lost row, the last code", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 3, .code = 7}, "a/boldnew"},
    {"a lost row that is there already", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 3, .code = 2}, "a/boldnew"},
    {"a lost row without room", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 3, .code = 8}, "a/boldnew"},
    {"a lost row with its texts", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 3, .code = 6}, "a/boldnew"},
    {"a secret was found and only the path is kept", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .piece = 1, .kind = 3, .state = 1, .code = 1, .taken_out = 1},
         "a/boldnew"},
    {"a secret was found and the texts are there", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1, .kind = 3,
         .state = 1, .code = 1, .taken_out = 1}, "a/boldnew"},
    {"a secret was found and the key is there", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .row = 1, .path_bytes = 3, .key_bytes = 3, .piece = 1, .kind = 3, .state = 1, .code = 1,
         .taken_out = 1}, "a/boldnew"},
};

static const rule_case closing_cases[] = {
    {"a file of a move closes the edit", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .before = {1}, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1,
         .mode_before = 1, .made_by = 3}, "a/b"},
    {"a file of a script closes the edit", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .before = {1}, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1,
         .mode_before = 1, .made_by = 2}, "a/b"},
    {"a file of a take-over closes the edit", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 4, .before = {1}, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1,
         .mode_before = 1, .made_by = 4}, "a/b"},
    {"a take-over changes only the mode and closes the edit", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .size = 4, .before = {1}, .after = {1}, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1,
         .mode = 2, .mode_before = 1, .made_by = 4}, "a/b"},
    {"a take-over sets a file back, moved comes later", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1, .mode_before = 1,
         .made_by = 4}, "a/b"},
    {"a take-over sets a file back and closes the edit", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .size = 4, .before = {1}, .after = {1}, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1,
         .mode = 1, .mode_before = 1, .made_by = 4}, "a/b"},
    {"a take-over of a file gone twice closes the edit", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .digest = {1}, .path_bytes = 3, .piece = 1, .last = 1, .made_by = 4}, "a/b"},
    {"a lost row closes the edit", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .piece = 1, .last = 1, .kind = 3,
         .state = 3, .code = 6}, "a/boldnew"},
    {"a row that is there already closes a move", false, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .piece = 1, .last = 1, .kind = 3,
         .state = 4, .code = 2}, "a/boldnew"},
    {"a row said again and there already closes the edit", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .old_bytes = 3, .new_bytes = 3, .piece = 1,
         .last = 1, .kind = 3, .state = 4, .code = 2}, "a/boldnew"},
    {"there already, with a secret, closes the edit", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .piece = 1, .last = 1, .kind = 3,
         .state = 4, .code = 2, .taken_out = 1}, "a/boldnew"},
    {"a row that is taken back closes the edit", true, &worktree_row_said_entry,
     &(const worktree_row_said){.workspace = 1, .edit = 1, .digest = {1}, .row = 1, .path_bytes = 3, .piece = 1, .last = 1, .kind = 3,
         .state = 2}, "a/boldnew"},
};

static const rule_case old_bytes_cases[] = {
    {"bytes taken out of a file that was not there", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 9, .size = 5, .added = 5, .after = {1}, .path_bytes = 3, .text_bytes = 5, .piece = 1,
         .mode = 1, .made_by = 1}, "a/btexts"},
    {"a change behind the beginning of a file that was not there", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .place = 5, .size = 5, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1, .made_by = 1}, "a/b"},
    {"bytes taken out of a file gone twice", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 9, .path_bytes = 3, .piece = 1, .made_by = 4}, "a/b"},
    {"bytes taken out of another repository", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .removed = 9, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 4, .made_by = 1}, "a/b"},
    {"another repository goes away", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 1, .before = {1}, .path_bytes = 3, .piece = 1, .mode_before = 4, .made_by = 1}, "a/b"},
};

static const rule_case same_content_cases[] = {
    {"a move leaves the content", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1, .mode = 1,
         .mode_before = 1, .made_by = 3, .as_version = 1}, "a/b"},
    {"the content stays and a move takes bytes out", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 9, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1,
         .mode = 1, .mode_before = 1, .made_by = 3, .as_version = 1}, "a/b"},
    {"the content stays and a move puts bytes in", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .added = 4, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3,
         .text_bytes = 4, .piece = 1, .mode = 1, .mode_before = 1, .made_by = 3, .as_version = 1}, "a/btext"},
    {"the content stays and a move has a place", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .place = 2, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1,
         .mode = 1, .mode_before = 1, .made_by = 3, .as_version = 1}, "a/b"},
    {"a move changes only the mode and takes bytes out", false, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3, .piece = 1,
         .mode = 2, .mode_before = 1, .made_by = 3}, "a/b"},
    {"a move changes the content", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .place = 2, .removed = 1, .added = 4, .size = 9, .before = {1}, .after = {2},
         .path_bytes = 3, .text_bytes = 4, .piece = 1, .mode = 1, .mode_before = 1, .made_by = 3}, "a/btext"},
    {"a script writes the same bytes again", true, &worktree_edited_entry,
     &(const worktree_edited){.workspace = 1, .edit = 2, .removed = 4, .added = 4, .size = 4, .before = {1}, .after = {1}, .path_bytes = 3,
         .text_bytes = 4, .piece = 1, .mode = 1, .mode_before = 1, .made_by = 2}, "a/btext"},
};

static const rule_case moved_cases[] = {
    {"a move with nothing to join", true, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 2, .edit = 1, .digest = {1}}, NULL},
    {"a move to an older version", true, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 3, .to_version = 2, .edit = 1, .digest = {1}}, NULL},
    {"a move to the version it stands on", false, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 1, .edit = 1, .digest = {1}}, NULL},
    {"a move without the digest of the tree", false, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 2, .edit = 1}, NULL},
    {"marks and choices in all files", true, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 2, .edit = 1, .digest = {1}, .both_changed = 3, .clashes = 2,
         .chosen = 1}, NULL},
    {"more marks and choices than files", false, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 2, .edit = 1, .digest = {1}, .both_changed = 3, .clashes = 2,
         .chosen = 2}, NULL},
    {"marks in a file that nobody changed", false, &worktree_moved_entry,
     &(const worktree_moved){.workspace = 1, .from_version = 1, .to_version = 2, .edit = 1, .digest = {1}, .clashes = 1}, NULL},
};

static const rule_case judged_cases[] = {
    {"an edit that counts", true, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .digest = {1}, .result = 1}, NULL},
    {"it counts and the tree is the same", true, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .digest = {1}, .result = 1, .same = 1}, NULL},
    {"it counts and has a reason", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .digest = {1}, .result = 1, .reason = 1}, NULL},
    {"it counts without a digest", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .result = 1}, NULL},
    {"it counts without a version", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .digest = {1}, .result = 1}, NULL},
    {"it counts and a piece is at fault", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .digest = {1}, .piece = 1, .result = 1}, NULL},
    {"an edit that is refused", true, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .version = 1, .piece = 1, .result = 2, .reason = 1}, NULL},
    {"refused, the workspace is not known", true, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .result = 2, .reason = 6}, NULL},
    {"refused without a reason", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .result = 2}, NULL},
    {"refused with a digest", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .digest = {1}, .result = 2, .reason = 1}, NULL},
    {"refused and the same tree", false, &worktree_edit_judged_entry,
     &(const worktree_edit_judged){.workspace = 1, .edit = 1, .result = 2, .reason = 1, .same = 1}, NULL},
};

static const rule_case fitted_cases[] = {
    {"it fits", true, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .result = 1}, "a/b\0c"},
    {"it fits without a digest", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .result = 1}, "a/b\0c"},
    {"it fits and has a reason", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .result = 1, .reason = 1}, "a/b\0c"},
    {"it fits and clashes", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .clashes = 1, .result = 1}, "a/b\0c"},
    {"it fits and loses a row", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .result = 1, .rows_lost = 1}, "a/b\0c"},
    {"it fits and names a file", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .paths_bytes = 4, .paths = 1, .result = 1}, "a/b\0c"},
    {"one file clashes", true, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .clashes = 1, .paths_bytes = 4, .paths = 1, .result = 2}, "a/b\0c"},
    {"a lost row alone is a clash", true, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .result = 2, .rows_lost = 1}, "a/b\0c"},
    {"a clash without a file or a row", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .result = 2}, "a/b\0c"},
    {"a clash with a digest", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .digest = {1}, .clashes = 1, .result = 2}, "a/b\0c"},
    {"a clash with a reason", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .clashes = 1, .result = 2, .reason = 1}, "a/b\0c"},
    {"a clash that counts two files and names one", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .clashes = 2, .paths_bytes = 4, .paths = 2, .result = 2}, "a/b\0c"},
    {"nobody can say", true, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .result = 3, .reason = 4}, "a/b\0c"},
    {"nobody can say, without a reason", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .result = 3}, "a/b\0c"},
    {"nobody can say, but files clash", false, &worktree_fitted_entry,
     &(const worktree_fitted){.workspace = 1, .version = 1, .wanted = 1, .clashes = 1, .result = 3, .reason = 1}, "a/b\0c"},
};

static uint32_t length_of_tail(const ev_entry *entry) {
    uint32_t length = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint16_t bytes = 0;
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        memcpy(&bytes, payload + entry->fields[index].offset, sizeof bytes);
        length += bytes;
    }
    return length;
}

static bool stored(const ev_entry *entry, uint32_t bytes) {
    return evcat_layout(entry, payload, bytes) == EVCAT_VALID && evcat_values(entry, payload, bytes) == EVCAT_VALID;
}

static void expect(ctest_t *test, const rule_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const rule_case *one = &cases[index];
        uint32_t bytes = one->entry->fixed_bytes;
        bool right = false;
        memcpy(payload, one->fixed, bytes);
        bytes += length_of_tail(one->entry);
        if (one->tail != NULL) memcpy(payload + one->entry->fixed_bytes, one->tail, bytes - one->entry->fixed_bytes);
        right = stored(one->entry, bytes) && worktree_record_holds(one->entry, payload, bytes) == one->want;
        CHECK_EQ_STR(test, right ? "" : one->name, "");
    }
}

static void t_digests_modes_and_sizes_of_an_edit_agree(ctest_t *test) {
    expect(test, edited_cases, sizeof edited_cases / sizeof edited_cases[0]);
}

static void t_only_a_move_or_a_take_over_has_no_file_before_and_after(ctest_t *test) {
    expect(test, gone_twice_cases, sizeof gone_twice_cases / sizeof gone_twice_cases[0]);
}

static void t_new_bytes_stand_in_one_place(ctest_t *test) {
    expect(test, text_cases, sizeof text_cases / sizeof text_cases[0]);
}

static void t_each_kind_of_a_row_has_its_texts(ctest_t *test) {
    expect(test, row_cases, sizeof row_cases / sizeof row_cases[0]);
}

static void t_the_state_of_a_row_agrees_with_its_code_and_texts(ctest_t *test) {
    expect(test, row_state_cases, sizeof row_state_cases / sizeof row_state_cases[0]);
}

static void t_a_piece_of_a_move_never_closes_the_edit(ctest_t *test) {
    expect(test, closing_cases, sizeof closing_cases / sizeof closing_cases[0]);
}

static void t_a_file_that_was_not_there_loses_no_bytes(ctest_t *test) {
    expect(test, old_bytes_cases, sizeof old_bytes_cases / sizeof old_bytes_cases[0]);
}

static void t_a_move_that_leaves_the_content_changes_no_bytes(ctest_t *test) {
    expect(test, same_content_cases, sizeof same_content_cases / sizeof same_content_cases[0]);
}

static void t_a_move_agrees_with_itself(ctest_t *test) {
    expect(test, moved_cases, sizeof moved_cases / sizeof moved_cases[0]);
}

static void t_what_is_said_about_an_edit_agrees(ctest_t *test) {
    expect(test, judged_cases, sizeof judged_cases / sizeof judged_cases[0]);
}

static void t_what_is_said_about_a_fit_agrees(ctest_t *test) {
    expect(test, fitted_cases, sizeof fitted_cases / sizeof fitted_cases[0]);
}

CTEST_SUITE("worktree_edit_rules",
            {"digests_modes_and_sizes_of_an_edit_agree", t_digests_modes_and_sizes_of_an_edit_agree},
            {"only_a_move_or_a_take_over_has_no_file_before_and_after", t_only_a_move_or_a_take_over_has_no_file_before_and_after},
            {"new_bytes_stand_in_one_place", t_new_bytes_stand_in_one_place},
            {"each_kind_of_a_row_has_its_texts", t_each_kind_of_a_row_has_its_texts},
            {"the_state_of_a_row_agrees_with_its_code_and_texts", t_the_state_of_a_row_agrees_with_its_code_and_texts},
            {"a_piece_of_a_move_never_closes_the_edit", t_a_piece_of_a_move_never_closes_the_edit},
            {"a_file_that_was_not_there_loses_no_bytes", t_a_file_that_was_not_there_loses_no_bytes},
            {"a_move_that_leaves_the_content_changes_no_bytes", t_a_move_that_leaves_the_content_changes_no_bytes},
            {"a_move_agrees_with_itself", t_a_move_agrees_with_itself},
            {"what_is_said_about_an_edit_agrees", t_what_is_said_about_an_edit_agrees},
            {"what_is_said_about_a_fit_agrees", t_what_is_said_about_a_fit_agrees})

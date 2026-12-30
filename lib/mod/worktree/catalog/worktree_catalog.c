#include "lib/mod/worktree/catalog/worktree_catalog.h"

static const ev_field worktree_version_read_fields[] = {
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(worktree_version_read, bytes), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(worktree_version_read, commit), .count = WORKTREE_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(worktree_version_read, tree), .count = WORKTREE_DIGEST_BYTES},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_version_read, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(worktree_version_read, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "files", .scalar = EV_U32, .offset = offsetof(worktree_version_read, files), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(worktree_version_read, id_bytes), .count = 1,
     .bounded = true, .low = WORKTREE_ID_BYTES_SHORT, .high = WORKTREE_ID_BYTES_LONG},
    {.name = "digest_form", .scalar = EV_U8, .offset = offsetof(worktree_version_read, digest_form), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(worktree_version_read, why), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_version_read, spare), .count = 5, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_opened_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(worktree_opened, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(worktree_opened, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(worktree_opened, before), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(worktree_opened, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(worktree_opened, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(worktree_opened, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(worktree_opened, answer_to), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(worktree_opened, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(worktree_opened, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_opened, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_BYTES_MOST},
    {.name = "limit_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_opened, limit_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_LIMIT_BYTES_MOST},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(worktree_opened, folders), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_MOST},
    {.name = "limits", .scalar = EV_U8, .offset = offsetof(worktree_opened, limits), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_LIMITS_MOST},
    {.name = "limit_form", .scalar = EV_U8, .offset = offsetof(worktree_opened, limit_form), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_LIMIT_ALL_BUT},
    {.name = "run_from", .scalar = EV_U8, .offset = offsetof(worktree_opened, run_from), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_RUN_OF_FACTORY},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(worktree_opened, caller), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_CALLER_PROGRAM},
    {.name = "landing_class", .scalar = EV_U8, .offset = offsetof(worktree_opened, landing_class), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_REPAIRS_PRODUCTION},
    {.name = "may_wait", .scalar = EV_U8, .offset = offsetof(worktree_opened, may_wait), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "secret_key", .scalar = EV_U8, .offset = offsetof(worktree_opened, secret_key), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "run_epoch", .scalar = EV_U32, .offset = offsetof(worktree_opened, run_epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field worktree_scope_asked_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_scope_asked, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_scope_asked, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "request", .scalar = EV_U64, .offset = offsetof(worktree_scope_asked, request), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(worktree_scope_asked, until_us), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(worktree_scope_asked, answer_to), .count = 1},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(worktree_scope_asked, settled), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(worktree_scope_asked, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_scope_asked, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_BYTES_MOST},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(worktree_scope_asked, folders), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(worktree_scope_asked, what), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_ASKS_NO},
    {.name = "may_wait", .scalar = EV_U8, .offset = offsetof(worktree_scope_asked, may_wait), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_scope_asked, spare), .count = 7, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_scope_changed_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_scope_changed, workspace), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "request", .scalar = EV_U64, .offset = offsetof(worktree_scope_changed, request), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "holder", .scalar = EV_U64, .offset = offsetof(worktree_scope_changed, holder), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(worktree_scope_changed, answer_to), .count = 1},
    {.name = "settled", .scalar = EV_U64, .offset = offsetof(worktree_scope_changed, settled), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(worktree_scope_changed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_scope_changed, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_BYTES_MOST},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, folders), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_MOST},
    {.name = "owned", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, owned), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, what), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_SCOPE_WITHDRAWN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, reason), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_SCOPE_NOT_OWNED},
    {.name = "hinders", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, hinders), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FOLDERS_MOST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_scope_changed, spare), .count = 5, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_edited_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_edited, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_edited, edit), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_edited, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(worktree_edited, place), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILE_BYTES_MOST},
    {.name = "removed", .scalar = EV_U32, .offset = offsetof(worktree_edited, removed), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILE_BYTES_MOST},
    {.name = "added", .scalar = EV_U32, .offset = offsetof(worktree_edited, added), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILE_BYTES_MOST},
    {.name = "size", .scalar = EV_U32, .offset = offsetof(worktree_edited, size), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_FILE_BYTES_MOST},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(worktree_edited, before), .count = WORKTREE_DIGEST_BYTES},
    {.name = "after", .scalar = EV_U8, .offset = offsetof(worktree_edited, after), .count = WORKTREE_DIGEST_BYTES},
    {.name = "blob", .scalar = EV_U8, .offset = offsetof(worktree_edited, blob), .count = WORKTREE_DIGEST_BYTES},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_edited, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_edited, path_bytes), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_PATH_MOST},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_edited, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_TEXT_MOST},
    {.name = "piece", .scalar = EV_U16, .offset = offsetof(worktree_edited, piece), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_PIECES_MOST},
    {.name = "last", .scalar = EV_U8, .offset = offsetof(worktree_edited, last), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "mode", .scalar = EV_U8, .offset = offsetof(worktree_edited, mode), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_MODE_REPOSITORY},
    {.name = "mode_before", .scalar = EV_U8, .offset = offsetof(worktree_edited, mode_before), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_MODE_REPOSITORY},
    {.name = "made_by", .scalar = EV_U8, .offset = offsetof(worktree_edited, made_by), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_MADE_BY_TAKE_OVER},
    {.name = "seal", .scalar = EV_U8, .offset = offsetof(worktree_edited, seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "as_version", .scalar = EV_U8, .offset = offsetof(worktree_edited, as_version), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "taken_out", .scalar = EV_U8, .offset = offsetof(worktree_edited, taken_out), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_edited, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_row_said_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_row_said, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_row_said, edit), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_row_said, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_row_said, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "row", .scalar = EV_U32, .offset = offsetof(worktree_row_said, row), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_row_said, path_bytes), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_PATH_MOST},
    {.name = "key_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_row_said, key_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ROW_KEY_MOST},
    {.name = "old_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_row_said, old_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ROW_TEXT_MOST},
    {.name = "new_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_row_said, new_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ROW_TEXT_MOST},
    {.name = "piece", .scalar = EV_U16, .offset = offsetof(worktree_row_said, piece), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_PIECES_MOST},
    {.name = "last", .scalar = EV_U8, .offset = offsetof(worktree_row_said, last), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(worktree_row_said, kind), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_ROW_DROP},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(worktree_row_said, state), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_ROW_IS_THERE},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(worktree_row_said, code), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_ROW_NO_ROOM},
    {.name = "seal", .scalar = EV_U8, .offset = offsetof(worktree_row_said, seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "taken_out", .scalar = EV_U8, .offset = offsetof(worktree_row_said, taken_out), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_row_said, spare), .count = 4, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_moved_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_moved, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "from_version", .scalar = EV_U64, .offset = offsetof(worktree_moved, from_version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "to_version", .scalar = EV_U64, .offset = offsetof(worktree_moved, to_version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_moved, edit), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_moved, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_moved, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "both_changed", .scalar = EV_U32, .offset = offsetof(worktree_moved, both_changed), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "clashes", .scalar = EV_U32, .offset = offsetof(worktree_moved, clashes), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "taken", .scalar = EV_U32, .offset = offsetof(worktree_moved, taken), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "pieces", .scalar = EV_U16, .offset = offsetof(worktree_moved, pieces), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_PIECES_MOST},
    {.name = "rows_lost", .scalar = EV_U8, .offset = offsetof(worktree_moved, rows_lost), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ROWS_LOST_MOST},
    {.name = "results", .scalar = EV_U8, .offset = offsetof(worktree_moved, results), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_RESULTS_CHANGE},
    {.name = "chosen", .scalar = EV_U32, .offset = offsetof(worktree_moved, chosen), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(worktree_moved, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_edit_judged_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_edit_judged, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_edit_judged, edit), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_edit_judged, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(worktree_edit_judged, version), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_edit_judged, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "files", .scalar = EV_U32, .offset = offsetof(worktree_edit_judged, files), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "rows", .scalar = EV_U16, .offset = offsetof(worktree_edit_judged, rows), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_ROWS_MOST},
    {.name = "piece", .scalar = EV_U16, .offset = offsetof(worktree_edit_judged, piece), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_PIECES_MOST},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(worktree_edit_judged, result), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_EDIT_REFUSED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(worktree_edit_judged, reason), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_EDIT_HAS_SECRET},
    {.name = "same", .scalar = EV_U8, .offset = offsetof(worktree_edit_judged, same), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_edit_judged, spare), .count = 5, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_fitted_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_fitted, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_fitted, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(worktree_fitted, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(worktree_fitted, wanted), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_fitted, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "clashes", .scalar = EV_U32, .offset = offsetof(worktree_fitted, clashes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_FILES_MOST},
    {.name = "paths_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_fitted, paths_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_PATHS_BYTES_MOST},
    {.name = "paths", .scalar = EV_U8, .offset = offsetof(worktree_fitted, paths), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_PATHS_MOST},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(worktree_fitted, result), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_FIT_NOT_KNOWN},
    {.name = "rows_lost", .scalar = EV_U8, .offset = offsetof(worktree_fitted, rows_lost), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ROWS_LOST_MOST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(worktree_fitted, reason), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_FIT_TOO_LONG},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_fitted, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_called_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_called, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(worktree_called, number), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_called, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "command_digest", .scalar = EV_U8, .offset = offsetof(worktree_called, command_digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "input_digest", .scalar = EV_U8, .offset = offsetof(worktree_called, input_digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "command_bytes", .scalar = EV_U32, .offset = offsetof(worktree_called, command_bytes), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_COMMAND_MOST},
    {.name = "input_bytes", .scalar = EV_U32, .offset = offsetof(worktree_called, input_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_INPUT_MOST},
    {.name = "hidden", .scalar = EV_U32, .offset = offsetof(worktree_called, hidden), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_COMMAND_MOST},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_called, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_COMMAND_TEXT_MOST},
    {.name = "seal", .scalar = EV_U8, .offset = offsetof(worktree_called, seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(worktree_called, way), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "late", .scalar = EV_U8, .offset = offsetof(worktree_called, late), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_called, spare), .count = 7, .bounded = true, .low = 0, .high = UINT8_MAX},
};

static const ev_field worktree_answered_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_answered, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_answered, call), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_answered, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_answered, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "milliseconds", .scalar = EV_U32, .offset = offsetof(worktree_answered, milliseconds), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "waited_ms", .scalar = EV_U32, .offset = offsetof(worktree_answered, waited_ms), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(worktree_answered, bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(worktree_answered, lines), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "code", .scalar = EV_I32, .offset = offsetof(worktree_answered, code), .count = 1},
    {.name = "end", .scalar = EV_U8, .offset = offsetof(worktree_answered, end), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_CALL_CLIENT_GONE},
    {.name = "where", .scalar = EV_U8, .offset = offsetof(worktree_answered, where), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_IN_BOX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(worktree_answered, cut), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "changed", .scalar = EV_U8, .offset = offsetof(worktree_answered, changed), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_LEFT_ALL},
    {.name = "kept", .scalar = EV_U8, .offset = offsetof(worktree_answered, kept), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(worktree_answered, spare_byte), .count = 3, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(worktree_answered, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_done_said_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_done_said, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_done_said, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(worktree_done_said, call), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "message_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_done_said, message_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_MESSAGE_MOST},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_done_said, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_BREAKS_BYTES_MOST},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(worktree_done_said, folders), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_BREAKS_MOST},
    {.name = "seal", .scalar = EV_U8, .offset = offsetof(worktree_done_said, seal), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_done_said, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_offered_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_offered, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_offered, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "done", .scalar = EV_U64, .offset = offsetof(worktree_offered, done), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "change", .scalar = EV_U64, .offset = offsetof(worktree_offered, change), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(worktree_offered, commit), .count = WORKTREE_DIGEST_BYTES},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(worktree_offered, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_REASON_MOST},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(worktree_offered, id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORKTREE_ID_BYTES_LONG},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(worktree_offered, result), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_OFFER_NO_ANSWER},
    {.name = "change_version", .scalar = EV_U32, .offset = offsetof(worktree_offered, change_version), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field worktree_line_seen_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(worktree_line_seen, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "landing", .scalar = EV_U64, .offset = offsetof(worktree_line_seen, landing), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(worktree_line_seen, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(worktree_line_seen, line), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(worktree_line_seen, source), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "doubted", .scalar = EV_U8, .offset = offsetof(worktree_line_seen, doubted), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(worktree_line_seen, spare_byte), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(worktree_line_seen, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_closed_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_closed, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_closed, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "landing", .scalar = EV_U64, .offset = offsetof(worktree_closed, landing), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "other", .scalar = EV_U64, .offset = offsetof(worktree_closed, other), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(worktree_closed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(worktree_closed, how), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_CLOSED_GOES_ON},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_closed, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_quiet_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_quiet, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(worktree_quiet, since_us), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(worktree_quiet, state), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_QUIET_OVER},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(worktree_quiet, spare), .count = 7, .bounded = true, .low = 0, .high = 0},
};

static const ev_field worktree_stopped_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(worktree_stopped, workspace), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(worktree_stopped, edit), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(worktree_stopped, digest), .count = WORKTREE_DIGEST_BYTES},
    {.name = "piece", .scalar = EV_U16, .offset = offsetof(worktree_stopped, piece), .count = 1, .bounded = true, .low = 0, .high = WORKTREE_PIECES_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(worktree_stopped, what), .count = 1,
     .bounded = true, .low = 1, .high = WORKTREE_STOPPED_TREE_DIGEST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(worktree_stopped, state), .count = 1, .bounded = true, .low = 1, .high = WORKTREE_STOP_OVER},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(worktree_stopped, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry worktree_version_read_entry = {
    .name = "worktree.version_read", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_version_read),
    .fields = worktree_version_read_fields, .field_count = sizeof worktree_version_read_fields / sizeof worktree_version_read_fields[0]};

const ev_entry worktree_opened_entry = {
    .name = "worktree.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_opened),
    .fields = worktree_opened_fields, .field_count = sizeof worktree_opened_fields / sizeof worktree_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_OPENED_TAIL_MOST};

const ev_entry worktree_scope_asked_entry = {
    .name = "worktree.scope_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_scope_asked),
    .fields = worktree_scope_asked_fields, .field_count = sizeof worktree_scope_asked_fields / sizeof worktree_scope_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_FOLDERS_BYTES_MOST};

const ev_entry worktree_scope_changed_entry = {
    .name = "worktree.scope_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_scope_changed),
    .fields = worktree_scope_changed_fields, .field_count = sizeof worktree_scope_changed_fields / sizeof worktree_scope_changed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_FOLDERS_BYTES_MOST};

const ev_entry worktree_edited_entry = {
    .name = "worktree.edited", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_edited),
    .fields = worktree_edited_fields, .field_count = sizeof worktree_edited_fields / sizeof worktree_edited_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_EDITED_TAIL_MOST};

const ev_entry worktree_row_said_entry = {
    .name = "worktree.row_said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_row_said),
    .fields = worktree_row_said_fields, .field_count = sizeof worktree_row_said_fields / sizeof worktree_row_said_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_ROW_TAIL_MOST};

const ev_entry worktree_moved_entry = {
    .name = "worktree.moved", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_moved),
    .fields = worktree_moved_fields, .field_count = sizeof worktree_moved_fields / sizeof worktree_moved_fields[0]};

const ev_entry worktree_edit_judged_entry = {
    .name = "worktree.edit_judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_edit_judged),
    .fields = worktree_edit_judged_fields, .field_count = sizeof worktree_edit_judged_fields / sizeof worktree_edit_judged_fields[0]};

const ev_entry worktree_fitted_entry = {
    .name = "worktree.fitted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_fitted),
    .fields = worktree_fitted_fields, .field_count = sizeof worktree_fitted_fields / sizeof worktree_fitted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_PATHS_BYTES_MOST};

const ev_entry worktree_called_entry = {
    .name = "worktree.called", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_called),
    .fields = worktree_called_fields, .field_count = sizeof worktree_called_fields / sizeof worktree_called_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_CALLED_TAIL_MOST};

const ev_entry worktree_answered_entry = {
    .name = "worktree.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_answered),
    .fields = worktree_answered_fields, .field_count = sizeof worktree_answered_fields / sizeof worktree_answered_fields[0]};

const ev_entry worktree_done_said_entry = {
    .name = "worktree.done_said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_done_said),
    .fields = worktree_done_said_fields, .field_count = sizeof worktree_done_said_fields / sizeof worktree_done_said_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_DONE_TAIL_MOST};

const ev_entry worktree_offered_entry = {
    .name = "worktree.offered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_offered),
    .fields = worktree_offered_fields, .field_count = sizeof worktree_offered_fields / sizeof worktree_offered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORKTREE_REASON_MOST};

const ev_entry worktree_line_seen_entry = {
    .name = "worktree.line_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_line_seen),
    .fields = worktree_line_seen_fields, .field_count = sizeof worktree_line_seen_fields / sizeof worktree_line_seen_fields[0]};

const ev_entry worktree_closed_entry = {
    .name = "worktree.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_closed),
    .fields = worktree_closed_fields, .field_count = sizeof worktree_closed_fields / sizeof worktree_closed_fields[0]};

const ev_entry worktree_quiet_entry = {
    .name = "worktree.quiet", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_quiet),
    .fields = worktree_quiet_fields, .field_count = sizeof worktree_quiet_fields / sizeof worktree_quiet_fields[0]};

const ev_entry worktree_stopped_entry = {
    .name = "worktree.stopped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(worktree_stopped),
    .fields = worktree_stopped_fields, .field_count = sizeof worktree_stopped_fields / sizeof worktree_stopped_fields[0]};

static const ev_entry *const worktree_entries[] = {
    &worktree_version_read_entry,
    &worktree_opened_entry,
    &worktree_scope_asked_entry,
    &worktree_scope_changed_entry,
    &worktree_edited_entry,
    &worktree_row_said_entry,
    &worktree_moved_entry,
    &worktree_edit_judged_entry,
    &worktree_fitted_entry,
    &worktree_called_entry,
    &worktree_answered_entry,
    &worktree_done_said_entry,
    &worktree_offered_entry,
    &worktree_line_seen_entry,
    &worktree_closed_entry,
    &worktree_quiet_entry,
    &worktree_stopped_entry,
};

const ev_catalog worktree_library = {
    .name = "worktree",
    .scope = EV_SCOPE_LIBRARY,
    .entries = worktree_entries,
    .entry_count = sizeof worktree_entries / sizeof worktree_entries[0],
};

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 9000 };

typedef struct rule_case {
    const char *name;
    bool want;
    const ev_entry *entry;
    const void *fixed;
    const char *tail;
} rule_case;

static unsigned char payload[ROOM];

static char long_text[ROOM];

static const rule_case version_cases[] = {
    {"a version read by its tree", true, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {1}, .digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"a version read by its commit", true, &worktree_version_read_entry,
     &(const worktree_version_read){.commit = {1}, .tree = {1}, .digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"no id of the tree", false, &worktree_version_read_entry,
     &(const worktree_version_read){.digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"no digest", false, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"an id of 21 bytes", false, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {1}, .digest = {1}, .project = 1, .id_bytes = 21, .digest_form = 1}, NULL},
    {"an id of 31 bytes", false, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {1}, .digest = {1}, .project = 1, .id_bytes = 31, .digest_form = 1}, NULL},
    {"an id of 32 bytes", true, &worktree_version_read_entry,
     &(const worktree_version_read){.commit = {[31] = 1}, .tree = {[31] = 1}, .digest = {1}, .project = 1, .id_bytes = 32, .digest_form = 1}, NULL},
    {"a commit of 20 bytes that goes on", false, &worktree_version_read_entry,
     &(const worktree_version_read){.commit = {[20] = 1}, .tree = {1}, .digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"a tree of 20 bytes that goes on", false, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {[31] = 1}, .digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
    {"a tree of 20 bytes ends with the twentieth", true, &worktree_version_read_entry,
     &(const worktree_version_read){.tree = {[19] = 1}, .digest = {1}, .project = 1, .id_bytes = 20, .digest_form = 1}, NULL},
};

static const rule_case opened_cases[] = {
    {"it only reads", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"a whole key of an item", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .item.seq = 1, .item.cluster = 1, .item.epoch = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"an item without its cluster", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .item.seq = 1, .item.epoch = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"an item without its epoch", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .item.seq = 1, .item.cluster = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"a cluster without an item", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .item.cluster = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"an epoch without an item", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .item.epoch = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"a run of the crew", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .run = 1, .project = 1, .run_from = 1, .caller = 2, .run_epoch = 1}, "a/b\0c\0"},
    {"a run of the crew without its epoch", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .run = 1, .project = 1, .run_from = 1, .caller = 2}, "a/b\0c\0"},
    {"an old run", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .run = 1, .project = 1, .run_from = 2, .caller = 2}, "a/b\0c\0"},
    {"an old run with an epoch", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .run = 1, .project = 1, .run_from = 2, .caller = 2, .run_epoch = 1}, "a/b\0c\0"},
    {"a run of nobody", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .run = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"no run, but somebody gave it", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .run_from = 2, .caller = 2}, "a/b\0c\0"},
    {"an epoch without a run", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .caller = 2, .run_epoch = 1}, "a/b\0c\0"},
    {"it goes on and waits", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .before = 1, .project = 1, .caller = 2, .may_wait = 1}, "a/b\0c\0"},
    {"it goes on and does not wait", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .before = 1, .project = 1, .caller = 2}, "a/b\0c\0"},
    {"it waits and goes on from nothing", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .caller = 2, .may_wait = 1}, "a/b\0c\0"},
    {"one folder and one limit", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .folders_bytes = 4, .limit_bytes = 2, .folders = 1, .limits = 1, .limit_form = 1,
         .caller = 2}, "a/b\0c\0"},
    {"a limit that nobody said", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .limit_bytes = 4, .limits = 1, .caller = 2}, "a/b\0c\0"},
    {"a limit of nothing", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .limit_form = 1, .caller = 2}, "a/b\0c\0"},
    {"two folders", true, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .folders_bytes = 6, .folders = 2, .caller = 2}, "a/b\0c\0"},
    {"two folders counted as one", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .folders_bytes = 6, .folders = 1, .caller = 2}, "a/b\0c\0"},
    {"one limit counted as two", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .limit_bytes = 4, .limits = 2, .limit_form = 2, .caller = 2}, "a/b\0c\0"},
    {"a folder without its zero byte", false, &worktree_opened_entry,
     &(const worktree_opened){.version = 1, .project = 1, .folders_bytes = 3, .folders = 1, .caller = 2}, "a/b\0c\0"},
};

static const rule_case scope_cases[] = {
    {"it wants a folder", true, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .folders_bytes = 4, .folders = 1, .what = 1}, "a/b\0"},
    {"it gives a folder back", true, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .folders_bytes = 4, .folders = 1, .what = 2}, "a/b\0"},
    {"it wants nothing", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .what = 1}, "a/b\0"},
    {"it gives nothing back", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .what = 2}, "a/b\0"},
    {"a wish about a request", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 1}, "a/b\0"},
    {"a wish counts its folders", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .folders_bytes = 4, .folders = 2, .what = 1}, "a/b\0"},
    {"a request is withdrawn", true, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .what = 3}, "a/b\0"},
    {"withdrawn, and nobody knows which", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .what = 3}, "a/b\0"},
    {"withdrawn, with folders", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 3}, "a/b\0"},
    {"a yes of a person", true, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .person = 1, .what = 4}, "a/b\0"},
    {"a yes of nobody", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .what = 4}, "a/b\0"},
    {"a no of a person", true, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .person = 1, .what = 5}, "a/b\0"},
    {"a no of nobody", false, &worktree_scope_asked_entry,
     &(const worktree_scope_asked){.workspace = 1, .request = 1, .what = 5}, "a/b\0"},
    {"a folder is given", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .owned = 1, .what = 1}, "a/b\0"},
    {"refused without a reason", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 2}, "a/b\0"},
    {"refused with a reason", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 2, .reason = 1}, "a/b\0"},
    {"it waits without a reason", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 3}, "a/b\0"},
    {"it waits with a reason", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 3, .reason = 2}, "a/b\0"},
    {"withdrawn needs no reason", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 5}, "a/b\0"},
    {"the first folder is in the way", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 2, .reason = 1, .hinders = 1}, "a/b\0"},
    {"a folder is in the way that is not there", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 2, .reason = 1, .hinders = 2}, "a/b\0"},
    {"a word that comes too late", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .what = 2, .reason = 15}, "a/b\0"},
    {"a word that comes too late and is given", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 1, .reason = 15}, "a/b\0"},
    {"no good path, and none is repeated", true, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .what = 2, .reason = 7}, "a/b\0"},
    {"no good path, and it is repeated", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 3, .folders = 1, .what = 2, .reason = 7, .hinders = 1}, "/a\0"},
    {"no good path, and a good one is named", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .folders = 1, .what = 2, .reason = 7}, "a/b\0"},
    {"no good path, and it waits", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .what = 3, .reason = 7}, "a/b\0"},
    {"no good path, and nothing is given", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .what = 1, .reason = 7}, "a/b\0"},
    {"folders that are not counted", false, &worktree_scope_changed_entry,
     &(const worktree_scope_changed){.workspace = 1, .request = 1, .folders_bytes = 4, .what = 1}, "a/b\0"},
};

static const rule_case called_cases[] = {
    {"a short command", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 4, .text_bytes = 4}, "text"},
    {"a command without a digest", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_bytes = 4, .text_bytes = 4}, "text"},
    {"an input with its digest", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .input_digest = {1}, .command_bytes = 4, .input_bytes = 9,
         .text_bytes = 4}, "text"},
    {"an input without a digest", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 4, .input_bytes = 9, .text_bytes = 4}, "text"},
    {"a digest without an input", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .input_digest = {1}, .command_bytes = 4, .text_bytes = 4}, "text"},
    {"all of it is hidden", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 4, .hidden = 4, .text_bytes = 4}, "text"},
    {"more is hidden than there is", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 4, .hidden = 5, .text_bytes = 4}, "text"},
    {"a short command that is cut", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 5, .text_bytes = 4}, "text"},
    {"a text that is longer than its command", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 3, .text_bytes = 4}, "text"},
    {"8192 bytes of 8193", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 8193, .text_bytes = 8192}, long_text},
    {"cut before a character of 4 bytes", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 8193, .text_bytes = 8189}, long_text},
    {"cut too early", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 8193, .text_bytes = 8188}, long_text},
    {"8192 bytes stand whole in the text", true, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 8192, .text_bytes = 8192}, long_text},
    {"8192 bytes that are cut", false, &worktree_called_entry,
     &(const worktree_called){.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 8192, .text_bytes = 8191}, long_text},
};

static const rule_case answered_cases[] = {
    {"it only looked", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .digest = {1}, .end = 1}, NULL},
    {"it left an edit", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .edit = 1, .digest = {1}, .end = 1, .changed = 1}, NULL},
    {"an edit that is not in the bits", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .edit = 1, .digest = {1}, .end = 1}, NULL},
    {"a bit without its edit", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .digest = {1}, .end = 1, .changed = 1}, NULL},
    {"a word about folders", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .digest = {1}, .end = 1, .changed = 2}, NULL},
    {"a move is an edit", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .edit = 1, .digest = {1}, .end = 1, .changed = 17}, NULL},
    {"a move that is no edit", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .digest = {1}, .end = 1, .changed = 16}, NULL},
    {"a move with an edit and without its bit", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .edit = 1, .digest = {1}, .end = 1, .changed = 16}, NULL},
    {"refused before it began", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .end = 4}, NULL},
    {"refused, but it left something", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .digest = {1}, .end = 4, .changed = 8}, NULL},
    {"bytes without a digest", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .bytes = 1, .end = 1}, NULL},
    {"kept without a digest", false, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .end = 1, .kept = 1}, NULL},
    {"cut off, no answer", true, &worktree_answered_entry,
     &(const worktree_answered){.workspace = 1, .call = 1, .end = 2}, NULL},
};

static const rule_case offer_cases[] = {
    {"done without a word", true, &worktree_done_said_entry,
     &(const worktree_done_said){.workspace = 1, .edit = 1}, "okay/b\0"},
    {"a message and a folder", true, &worktree_done_said_entry,
     &(const worktree_done_said){.workspace = 1, .edit = 1, .message_bytes = 2, .folders_bytes = 5, .folders = 1}, "oka/ab\0"},
    {"a folder that is not counted", false, &worktree_done_said_entry,
     &(const worktree_done_said){.workspace = 1, .edit = 1, .message_bytes = 2, .folders_bytes = 5}, "okay/b\0"},
    {"a folder with a line feed", false, &worktree_done_said_entry,
     &(const worktree_done_said){.workspace = 1, .edit = 1, .folders_bytes = 4, .folders = 1}, "a\nb\0"},
    {"a message with a line feed", true, &worktree_done_said_entry,
     &(const worktree_done_said){.workspace = 1, .edit = 1, .message_bytes = 3}, "a\nb"},
    {"an offer is taken", true, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .change = 1, .commit = {1}, .id_bytes = 20, .result = 1, .change_version = 1}, "why\nnot"},
    {"taken without a commit", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .result = 1}, "why\nnot"},
    {"a commit without its length", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {1}, .result = 1}, "why\nnot"},
    {"a length without a commit", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .id_bytes = 20, .result = 2}, "why\nnot"},
    {"a commit of 21 bytes", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {1}, .id_bytes = 21, .result = 1}, "why\nnot"},
    {"a commit of 20 bytes that goes on", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {[20] = 1}, .id_bytes = 20, .result = 1}, "why\nnot"},
    {"a commit of 32 bytes", true, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {[31] = 1}, .id_bytes = 32, .result = 1}, "why\nnot"},
    {"a change without its version", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .change = 1, .commit = {1}, .id_bytes = 20, .result = 1}, "why\nnot"},
    {"a version without its change", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {1}, .id_bytes = 20, .result = 1, .change_version = 1}, "why\nnot"},
    {"nothing was made", true, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .result = 4}, "why\nnot"},
    {"a reason of one line", true, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {1}, .reason_bytes = 3, .id_bytes = 20, .result = 2}, "why\nnot"},
    {"a reason of two lines", false, &worktree_offered_entry,
     &(const worktree_offered){.workspace = 1, .done = 1, .commit = {1}, .reason_bytes = 7, .id_bytes = 20, .result = 2}, "why\nnot"},
};

static const rule_case closed_cases[] = {
    {"landed", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .landing = 1, .how = 1}, NULL},
    {"landed, nobody knows where", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .how = 1}, NULL},
    {"given up", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .how = 2}, NULL},
    {"given up and landed", false, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .landing = 1, .how = 2}, NULL},
    {"landed and another one goes on", false, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .other = 1, .how = 1}, NULL},
    {"given up and another one is in the way", false, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .other = 1, .how = 2}, NULL},
    {"not opened", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .how = 3}, NULL},
    {"not opened, another one is in the way", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .other = 1, .how = 3}, NULL},
    {"another one goes on", true, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .other = 1, .how = 4}, NULL},
    {"another one goes on, nobody knows which", false, &worktree_closed_entry,
     &(const worktree_closed){.workspace = 1, .how = 4}, NULL},
    {"a line with codes that nobody knows yet", true, &worktree_line_seen_entry,
     &(const worktree_line_seen){.version = 1, .project = 1, .line = 9, .source = 9, .doubted = 9}, NULL},
    {"a silence", true, &worktree_quiet_entry,
     &(const worktree_quiet){.workspace = 1, .since_us = 1, .state = 1}, NULL},
    {"a stop", true, &worktree_stopped_entry,
     &(const worktree_stopped){.workspace = 1, .what = 1, .state = 1}, NULL},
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

static void t_ids_and_digest_of_a_version_agree(ctest_t *test) {
    expect(test, version_cases, sizeof version_cases / sizeof version_cases[0]);
}

static void t_an_opening_agrees_with_itself(ctest_t *test) {
    expect(test, opened_cases, sizeof opened_cases / sizeof opened_cases[0]);
}

static void t_words_about_folders_agree(ctest_t *test) {
    expect(test, scope_cases, sizeof scope_cases / sizeof scope_cases[0]);
}

static void t_a_command_agrees_with_its_text(ctest_t *test) {
    expect(test, called_cases, sizeof called_cases / sizeof called_cases[0]);
}

static void t_an_answer_agrees_with_what_it_left(ctest_t *test) {
    expect(test, answered_cases, sizeof answered_cases / sizeof answered_cases[0]);
}

static void t_a_done_and_its_offer_agree(ctest_t *test) {
    expect(test, offer_cases, sizeof offer_cases / sizeof offer_cases[0]);
}

static void t_an_end_agrees_with_what_follows(ctest_t *test) {
    expect(test, closed_cases, sizeof closed_cases / sizeof closed_cases[0]);
}

static void t_a_long_command_is_marked(ctest_t *test) {
    worktree_called called = {.command_bytes = 8193, .text_bytes = 8192};
    CHECK(test, worktree_command_is_cut(&called));
    called.command_bytes = 8192;
    CHECK(test, !worktree_command_is_cut(&called));
}

static bool began_at(uint32_t behind, int64_t written_us, int64_t want_us) {
    worktree_called called = {.workspace = 1};
    int64_t began_us = -1;
    for (uint32_t index = 0; index < sizeof behind; index++) called.spare[3 + index] = (uint8_t)(behind >> 8u * index & UINT8_MAX);
    if (!worktree_call_began(&called, written_us, &began_us)) return want_us == -1 && began_us == -1;
    return began_us == want_us;
}

static void t_the_beginning_of_a_late_call(ctest_t *test) {
    static const struct {
        uint32_t behind;
        int64_t written_us;
        int64_t want_us;
    } cases[] = {
        {3600000, 1800000000000000, 1799996400000000}, {1, 1800000000000000, 1799999999999000},
        {UINT32_MAX - 1, 1800000000000000, 1795705032706000}, {0, 1800000000000000, -1}, {UINT32_MAX, 1800000000000000, -1},
        {3600000, 3600000000, 0}, {3600000, 3599999999, -1}, {3600000, INT64_MIN, -1},
    };
    worktree_called called = {.spare = {0, 0, 0, 0x80, 0xEE, 0x36, 0}};
    int64_t began = 0;
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, began_at(cases[index].behind, cases[index].written_us, cases[index].want_us));
    }
    CHECK(test, worktree_call_began(&called, 3600000005, &began));
    CHECK_EQ_I64(test, began, 5);
    for (size_t index = 0; index < 3; index++) {
        called.spare[index] = 1;
        CHECK(test, !worktree_call_began(&called, 3600000005, &began));
        called.spare[index] = 0;
    }
}

static void t_the_other_spare_bytes_of_a_call_stay_zero(ctest_t *test) {
    worktree_called called = {.workspace = 1, .number = 1, .command_digest = {1}, .command_bytes = 1, .text_bytes = 1};
    for (size_t index = 0; index < sizeof called.spare; index++) {
        called.spare[index] = UINT8_MAX;
        memcpy(payload, &called, sizeof called);
        payload[sizeof called] = 'x';
        CHECK_EQ_I64(test, worktree_record_holds(&worktree_called_entry, payload, sizeof called + 1), index >= 3);
        called.spare[index] = 0;
    }
}

static void t_the_entry_of_another_catalog_never_holds(ctest_t *test) {
    memset(payload, 0, sizeof payload);
    CHECK(test, !worktree_record_holds(&ev_rt_started_entry, payload, ev_rt_started_entry.fixed_bytes));
}

static void t_a_record_with_a_wrong_length_never_holds(ctest_t *test) {
    const worktree_quiet quiet = {.workspace = 1, .since_us = 1, .state = 1};
    memcpy(payload, &quiet, sizeof quiet);
    CHECK(test, worktree_record_holds(&worktree_quiet_entry, payload, sizeof quiet));
    CHECK(test, !worktree_record_holds(&worktree_quiet_entry, payload, sizeof quiet - 1));
    CHECK(test, !worktree_record_holds(&worktree_quiet_entry, payload, sizeof quiet + 1));
}

CTEST_SUITE("worktree_rules",
            {"ids_and_digest_of_a_version_agree", t_ids_and_digest_of_a_version_agree},
            {"an_opening_agrees_with_itself", t_an_opening_agrees_with_itself},
            {"words_about_folders_agree", t_words_about_folders_agree},
            {"a_command_agrees_with_its_text", t_a_command_agrees_with_its_text},
            {"an_answer_agrees_with_what_it_left", t_an_answer_agrees_with_what_it_left},
            {"a_done_and_its_offer_agree", t_a_done_and_its_offer_agree},
            {"an_end_agrees_with_what_follows", t_an_end_agrees_with_what_follows},
            {"a_long_command_is_marked", t_a_long_command_is_marked},
            {"the_beginning_of_a_late_call", t_the_beginning_of_a_late_call},
            {"the_other_spare_bytes_of_a_call_stay_zero", t_the_other_spare_bytes_of_a_call_stay_zero},
            {"the_entry_of_another_catalog_never_holds", t_the_entry_of_another_catalog_never_holds},
            {"a_record_with_a_wrong_length_never_holds", t_a_record_with_a_wrong_length_never_holds})

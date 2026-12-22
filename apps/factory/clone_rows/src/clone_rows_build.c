#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"

static const char clone_rows_hooks_option[] = "--config=core.hooksPath=";
static const char clone_rows_setting[] = "-c";
static const char clone_rows_gate_url[] = "submodule.gate.url=";
static const char clone_rows_dashes[] = "--";
static const char clone_rows_here[] = ".";

static const char *const copy_words[] = {"clone", "--quiet", "--no-checkout", "--no-hardlinks", "--template="};
static const char *const sparse_words[] = {"sparse-checkout", "set", "--no-cone", "*", "!AGENTS.md", "!CLAUDE.md",
                                           "!opencode.json", "!opencode.jsonc", "!.opencode/", "!.claude/", "!.agents/"};
static const char *const switch_words[] = {"switch", "--quiet", "--detach"};
static const char *const unremote_words[] = {"remote", "remove", "origin"};
static const char *const base_words[] = {"rev-parse", "--verify", "HEAD"};
static const char *const gate_words[] = {"submodule", "update", "--quiet", "--init", "gate"};
static const char *const file_words[] = {"-c", "protocol.file.allow=always"};
static const char *const size_words[] = {"-s", "--block-size=1", "."};

static bool put_piece(clone_rows_list *list, const char *head, const char *tail) {
    size_t head_len = strlen(head);
    size_t tail_len = tail == NULL ? 0u : strlen(tail);
    char *start = list->text + list->used;
    if (list->count >= CLONE_ROWS_PIECES_MAX || head_len + tail_len + 1u > CLONE_ROWS_TEXT_BYTES - list->used) return false;
    memcpy(start, head, head_len);
    if (tail_len > 0u) memcpy(start + head_len, tail, tail_len);
    start[head_len + tail_len] = '\0';
    list->used += head_len + tail_len + 1u;
    list->pieces[list->count] = (clone_rows_piece){.text = start, .slot = CLONE_ROWS_FIXED};
    list->count++;
    return true;
}

static bool put_words(clone_rows_list *list, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!put_piece(list, words[index], NULL)) return false;
    }
    return true;
}

static bool put_revision(clone_rows_list *list) {
    if (list->count >= CLONE_ROWS_PIECES_MAX) return false;
    list->pieces[list->count] = (clone_rows_piece){.text = NULL, .slot = CLONE_ROWS_REVISION};
    list->count++;
    return true;
}

static bool build_copy(const clone_rows_spec *spec, clone_rows_list *list) {
    if (!put_piece(list, spec->git, NULL) || !put_words(list, copy_words, sizeof copy_words / sizeof copy_words[0])) {
        return false;
    }
    if (!put_piece(list, clone_rows_hooks_option, spec->hooks) || !put_piece(list, clone_rows_dashes, NULL)) return false;
    return put_piece(list, spec->mirror, NULL) && put_piece(list, clone_rows_here, NULL);
}

static bool build_git(const clone_rows_spec *spec, clone_rows_list *list, const char *const *words, size_t count) {
    return put_piece(list, spec->git, NULL) && put_words(list, words, count);
}

static bool build_gate(const clone_rows_spec *spec, clone_rows_list *list) {
    if (!build_git(spec, list, file_words, sizeof file_words / sizeof file_words[0])) return false;
    if (!put_piece(list, clone_rows_setting, NULL) || !put_piece(list, clone_rows_gate_url, spec->gate)) return false;
    return put_words(list, gate_words, sizeof gate_words / sizeof gate_words[0]);
}

static bool build_step(const clone_rows_spec *spec, uint8_t step, clone_rows_list *list) {
    if (step == CLONE_ROWS_COPY) return build_copy(spec, list);
    if (step == CLONE_ROWS_SPARSE) return build_git(spec, list, sparse_words, sizeof sparse_words / sizeof sparse_words[0]);
    if (step == CLONE_ROWS_SWITCH) {
        return build_git(spec, list, switch_words, sizeof switch_words / sizeof switch_words[0]) && put_revision(list);
    }
    if (step == CLONE_ROWS_UNREMOTE) {
        return build_git(spec, list, unremote_words, sizeof unremote_words / sizeof unremote_words[0]);
    }
    if (step == CLONE_ROWS_BASE) return build_git(spec, list, base_words, sizeof base_words / sizeof base_words[0]);
    if (step == CLONE_ROWS_GATE) return build_gate(spec, list);
    return put_piece(list, spec->usage, NULL) && put_words(list, size_words, sizeof size_words / sizeof size_words[0]);
}

bool clone_rows_build(const clone_rows_spec *spec, uint8_t step, clone_rows_list *list) {
    if (list == NULL) return false;
    memset(list, 0, sizeof *list);
    if (!clone_rows_spec_ok(spec) || step >= CLONE_ROWS_STEPS || !build_step(spec, step, list)) {
        memset(list, 0, sizeof *list);
        return false;
    }
    return true;
}

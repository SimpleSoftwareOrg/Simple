#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

static const char usage_text[] = "usage: designcheck [--json|--rules|--tree|--order] [--figures NAME,NAME] FOLDER\n";
static const char too_large_text[] = "designcheck: output_too_large: the output is larger than the limit in the README, nothing is printed\n";

static const char *const mode_words[] = {
    [DESIGNCHECK_JSON] = "--json",
    [DESIGNCHECK_RULE_LINES] = "--rules",
    [DESIGNCHECK_TREE] = "--tree",
    [DESIGNCHECK_ORDER] = "--order",
};

static bool read_figures(const char *raw, designcheck_words *words) {
    core_str_t rest = core_str_from_cstr(raw);
    core_str_t item;
    while (rest.len > 0u) {
        if (words->figure_count >= DESIGNCHECK_FIGURES) return false;
        (void)core_str_split_once(rest, core_str_from_cstr(","), &item, &rest);
        if (item.len == 0u) return false;
        words->figures[words->figure_count++] = item;
    }
    return true;
}

static bool read_mode(const char *word, designcheck_words *words) {
    for (uint32_t mode = DESIGNCHECK_JSON; mode <= DESIGNCHECK_ORDER; mode++) {
        if (strcmp(word, mode_words[mode]) != 0) continue;
        words->mode = (designcheck_mode)mode;
        return true;
    }
    return false;
}

static bool read_words(const designcheck_call *call, designcheck_words *words) {
    for (int index = 1; index < call->count; index++) {
        const char *word = call->words[index];
        if (strcmp(word, "--figures") == 0 && index + 1 < call->count) {
            index++;
            if (!read_figures(call->words[index], words)) return false;
        } else if (strncmp(word, "--", 2u) == 0) {
            if (!read_mode(word, words)) return false;
        } else if (words->folder == NULL) {
            words->folder = word;
        } else {
            return false;
        }
    }
    return words->folder != NULL;
}

static bool write_view(const designcheck_state *state, bool for_tree, core_buf_t *into, int *code) {
    bool written = for_tree ? designcheck_write_tree(state, into) : designcheck_write_order(state, into);
    if (written || core_buf_overflow(into)) return written;
    *code = 2;
    return designcheck_write_tree_error(state, for_tree, into);
}

static bool write_answer(const designcheck_state *state, core_buf_t *into, int *code) {
    designcheck_mode mode = state->scratch.words.mode;
    bool view = mode == DESIGNCHECK_TREE || mode == DESIGNCHECK_ORDER;
    if (*code == 2) return designcheck_write_error(state, into);
    if (mode == DESIGNCHECK_RULE_LINES) return designcheck_write_rules(state, into);
    if (mode == DESIGNCHECK_JSON) return designcheck_write_json(state, into);
    if (view && *code == 0) return write_view(state, mode == DESIGNCHECK_TREE, into, code);
    return designcheck_write_plain(state, into);
}

static int refuse(designcheck_call *call, const char *text) {
    call->text = core_str_from_cstr(text);
    call->to_errors = true;
    return 2;
}

int designcheck_command(designcheck_call *call, designcheck_state *state) {
    core_buf_t into;
    if (call == NULL || state == NULL) return 2;
    designcheck_reset(state);
    designcheck_words *words = &state->scratch.words;
    if (!read_words(call, words)) return refuse(call, usage_text);
    if (!core_buf_init(&into, call->out, call->out_bytes)) return refuse(call, too_large_text);
    designcheck_options options = {.figures = words->figures, .figure_count = words->figure_count};
    int code = designcheck_run_folder(words->folder, &options, state);
    if (!write_answer(state, &into, &code)) return refuse(call, too_large_text);
    bool view = words->mode == DESIGNCHECK_TREE || words->mode == DESIGNCHECK_ORDER;
    call->text = core_buf_str(&into);
    call->to_errors = code == 2 || (view && code == 1);
    return code;
}

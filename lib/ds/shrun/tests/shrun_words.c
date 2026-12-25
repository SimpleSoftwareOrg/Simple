#include <string.h>

#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_WORDS_MOST_CHANGES = 64,
    SHRUN_WORDS_KIND_ECHO = 0,
    SHRUN_WORDS_KIND_CAT,
    SHRUN_WORDS_KIND_TRUE,
    SHRUN_WORDS_KIND_FALSE,
    SHRUN_WORDS_KIND_COUNT,
    SHRUN_WORDS_KIND_UPPER,
    SHRUN_WORDS_KIND_FIRST,
    SHRUN_WORDS_KIND_FAIL,
    SHRUN_WORDS_KIND_RM,
    SHRUN_WORDS_KIND_STOP,
    SHRUN_WORDS_KIND_NOTE,
    SHRUN_WORDS_KIND_FOLDER
};

typedef struct shrun_words_state {
    shrun_ask ask;
    uint8_t kind;
    uint8_t exit_code;
    bool used_input;
    bool pending_space;
    bool counted;
    bool to_errors;
    size_t word_index;
    size_t offset;
    uint64_t lines;
    char text_buf[1024];
    size_t text_len;
    size_t change_count;
    shrun_kind change_kind[SHRUN_WORDS_MOST_CHANGES];
    core_str_t change_path[SHRUN_WORDS_MOST_CHANGES];
    char path_buf[TREEROWS_PATH_ROOM];
    char saved_paths[SHRUN_WORDS_MOST_CHANGES][TREEROWS_PATH_ROOM];
} shrun_words_state;

static shrun_words_state g_state;

static bool shrun_words_is(core_str_t word, const char *name) {
    return core_str_eq(word, core_str_from_cstr(name));
}

static uint8_t shrun_words_kind_of(core_str_t name) {
    static const char *const names[] = {"echo", "cat", "true", "false", "count", "upper", "first", "fail", "rm", "stop", "note", "folder"};
    for (uint8_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (shrun_words_is(name, names[index])) return index;
    }
    return SHRUN_WORDS_KIND_STOP;
}

static bool shrun_words_is_link(const treerows_row *row) {
    return row != NULL && (row->mode == TREEROWS_LINK || row->mode == TREEROWS_REPOSITORY);
}

static bool shrun_words_path_ok(const shrun_ask *ask, core_str_t path) {
    size_t start = 0;
    for (size_t spot = 0; spot <= path.len; spot++) {
        treerows_entry entry = {0};
        if (spot < path.len && path.ptr[spot] != '/') continue;
        core_str_t part = {path.ptr + start, spot - start};
        if (part.len == 0 || shrun_words_is(part, ".") || shrun_words_is(part, "..")) return false;
        if (shrun_tree_find(ask->tree, (core_str_t){path.ptr, spot}, &entry) && shrun_words_is_link(entry.row)) return false;
        start = spot + 1u;
    }
    return true;
}

static core_str_t shrun_words_strip_lead(core_str_t word, core_str_t place) {
    core_str_t rest = word;
    if (core_str_starts_with(rest, place) && rest.len > place.len && rest.ptr[place.len] == '/') {
        rest = (core_str_t){rest.ptr + place.len + 1u, rest.len - place.len - 1u};
    }
    while (core_str_starts_with(rest, core_str_from_cstr("./"))) rest = (core_str_t){rest.ptr + 2u, rest.len - 2u};
    if (rest.len != 0 && rest.ptr[rest.len - 1u] == '/') rest.len--;
    return rest;
}

static bool shrun_words_norm(const shrun_ask *ask, core_str_t word, char out[TREEROWS_PATH_ROOM], size_t *length) {
    core_str_t rest = {0};
    if (core_str_eq(word, ask->place)) {
        *length = 0;
        return true;
    }
    rest = shrun_words_strip_lead(word, ask->place);
    if (rest.len == 0 || shrun_words_is(rest, ".")) {
        *length = 0;
        return true;
    }
    if (rest.len > TREEROWS_PATH_MOST || !shrun_words_path_ok(ask, rest)) return false;
    memcpy(out, rest.ptr, rest.len);
    *length = rest.len;
    return true;
}

static size_t shrun_words_emit(shrun_text *into, const char *bytes, size_t len, size_t *budget) {
    size_t room = into->most - into->length;
    size_t take = len;
    if (take > *budget) take = *budget;
    if (take > room) take = room;
    if (take != 0) memcpy(into->bytes + into->length, bytes, take);
    into->length += take;
    *budget -= take;
    return take;
}

static shrun_answer shrun_words_wait_answer(const shrun_text *into) {
    return into->length == into->most ? SHRUN_FULL : SHRUN_MORE;
}

static void shrun_words_buf_add(const char *bytes, size_t len) {
    size_t room = sizeof g_state.text_buf - g_state.text_len;
    if (len > room) len = room;
    if (len != 0) memcpy(g_state.text_buf + g_state.text_len, bytes, len);
    g_state.text_len += len;
}

static void shrun_words_set_error(const char *lead, core_str_t word, const char *tail) {
    g_state.exit_code = 1;
    g_state.text_len = 0;
    shrun_words_buf_add(lead, strlen(lead));
    shrun_words_buf_add(word.ptr, word.len);
    shrun_words_buf_add(tail, strlen(tail));
    g_state.offset = 0;
    g_state.to_errors = true;
}

static shrun_answer shrun_words_drain_buf(shrun_text *into, size_t *left) {
    while (g_state.offset < g_state.text_len) {
        size_t sent = shrun_words_emit(into, g_state.text_buf + g_state.offset, g_state.text_len - g_state.offset, left);
        g_state.offset += sent;
        if (g_state.offset < g_state.text_len) return shrun_words_wait_answer(into);
    }
    return SHRUN_DONE;
}

static shrun_answer shrun_words_echo_step(shrun_text *into, size_t budget) {
    size_t left = budget != 0 ? budget : 1u;
    while (g_state.word_index < g_state.ask.count) {
        core_str_t word = g_state.ask.words[g_state.word_index];
        if (g_state.pending_space) {
            if (shrun_words_emit(into, " ", 1, &left) == 0) return shrun_words_wait_answer(into);
            g_state.pending_space = false;
        }
        if (word.len != 0) {
            g_state.offset += shrun_words_emit(into, word.ptr + g_state.offset, word.len - g_state.offset, &left);
            if (g_state.offset < word.len) return shrun_words_wait_answer(into);
        }
        g_state.word_index++;
        g_state.offset = 0;
        g_state.pending_space = g_state.word_index < g_state.ask.count;
    }
    return shrun_words_emit(into, "\n", 1, &left) == 1u ? SHRUN_DONE : shrun_words_wait_answer(into);
}

static shrun_answer shrun_words_pipe_text(shrun_text *output, size_t budget, bool to_upper, bool only_first) {
    static const char upper_tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    size_t left = budget != 0 ? budget : 1u;
    core_str_t src = g_state.ask.input;
    g_state.used_input = true;
    while (g_state.offset < src.len) {
        char byte = src.ptr[g_state.offset];
        uint8_t code = (uint8_t)byte;
        if (to_upper && code >= 'a' && code <= 'z') byte = upper_tab[code - 'a'];
        if (shrun_words_emit(output, &byte, 1, &left) == 0) return shrun_words_wait_answer(output);
        g_state.offset++;
        if (only_first && byte == '\n') return SHRUN_DONE;
    }
    return SHRUN_DONE;
}

static void shrun_words_put_rev(const char *rev, size_t len) {
    g_state.text_len = 0;
    while (len > 0) {
        len--;
        g_state.text_buf[g_state.text_len] = rev[len];
        g_state.text_len++;
    }
    g_state.text_buf[g_state.text_len] = '\n';
    g_state.text_len++;
}

static void shrun_words_format_count(void) {
    static const char digits[] = "0123456789";
    uint64_t val = g_state.lines;
    char rev[24];
    size_t len = 0;
    do {
        rev[len] = digits[val % 10u];
        len++;
        val /= 10u;
    } while (val != 0);
    shrun_words_put_rev(rev, len);
    g_state.offset = 0;
    g_state.counted = true;
}

static shrun_answer shrun_words_count_step(shrun_text *output, size_t budget) {
    size_t left = budget != 0 ? budget : 1u;
    core_str_t src = g_state.ask.input;
    g_state.used_input = true;
    if (!g_state.counted) {
        size_t take = src.len - g_state.offset;
        if (take > left) take = left;
        for (size_t index = 0; index < take; index++) {
            if (src.ptr[g_state.offset + index] == '\n') g_state.lines++;
        }
        g_state.offset += take;
        if (g_state.offset < src.len) return SHRUN_MORE;
        shrun_words_format_count();
    }
    return shrun_words_drain_buf(output, &left);
}

static shrun_answer shrun_words_flush_error(shrun_text *errors, size_t *left) {
    shrun_answer answer = shrun_words_drain_buf(errors, left);
    if (answer != SHRUN_DONE) return answer;
    g_state.to_errors = false;
    g_state.offset = 0;
    g_state.word_index++;
    return errors->length != 0 ? SHRUN_FULL : SHRUN_DONE;
}

static shrun_answer shrun_words_stream(shrun_text *output, size_t *left, core_str_t bytes) {
    while (g_state.offset < bytes.len) {
        g_state.offset += shrun_words_emit(output, bytes.ptr + g_state.offset, bytes.len - g_state.offset, left);
        if (g_state.offset < bytes.len) return shrun_words_wait_answer(output);
    }
    g_state.word_index++;
    g_state.offset = 0;
    return SHRUN_DONE;
}

static shrun_answer shrun_words_cat_file(shrun_text *output, size_t *left, core_str_t word) {
    treerows_entry entry = {0};
    core_str_t bytes = {0};
    size_t path_len = 0;
    if (!shrun_words_norm(&g_state.ask, word, g_state.path_buf, &path_len)) return SHRUN_NOT_OURS;
    if (!shrun_tree_find(g_state.ask.tree, (core_str_t){g_state.path_buf, path_len}, &entry)) {
        shrun_words_set_error("cat: ", word, ": No such file or directory\n");
        return SHRUN_MORE;
    }
    if (entry.row == NULL) {
        shrun_words_set_error("cat: ", word, ": Is a directory\n");
        return SHRUN_MORE;
    }
    if (!shrun_tree_bytes(g_state.ask.tree, entry.row, &bytes)) return SHRUN_NOT_OURS;
    return shrun_words_stream(output, left, bytes);
}

static shrun_answer shrun_words_cat_one(shrun_text *output, shrun_text *errors, size_t *left) {
    shrun_answer step = SHRUN_DONE;
    if (g_state.to_errors) {
        return output->length != 0 ? SHRUN_FULL : shrun_words_flush_error(errors, left);
    }
    step = shrun_words_cat_file(output, left, g_state.ask.words[g_state.word_index]);
    if (!g_state.to_errors) return step;
    return output->length != 0 ? SHRUN_FULL : shrun_words_flush_error(errors, left);
}

static shrun_answer shrun_words_cat_step(shrun_text *output, shrun_text *errors, size_t budget) {
    size_t left = budget != 0 ? budget : 1u;
    if (g_state.ask.count == 1u) return shrun_words_pipe_text(output, left, false, false);
    while (g_state.word_index < g_state.ask.count) {
        shrun_answer step = shrun_words_cat_one(output, errors, &left);
        if (step != SHRUN_DONE) return step;
    }
    return SHRUN_DONE;
}

static shrun_answer shrun_words_rm_one(core_str_t word) {
    treerows_entry entry = {0};
    size_t path_len = 0;
    if (!shrun_words_norm(&g_state.ask, word, g_state.path_buf, &path_len)) return SHRUN_NOT_OURS;
    if (!shrun_tree_find(g_state.ask.tree, (core_str_t){g_state.path_buf, path_len}, &entry)) {
        shrun_words_set_error("rm: cannot remove '", word, "': No such file or directory\n");
        return SHRUN_MORE;
    }
    if (entry.row == NULL) {
        shrun_words_set_error("rm: cannot remove '", word, "': Is a directory\n");
        return SHRUN_MORE;
    }
    if (g_state.change_count >= SHRUN_WORDS_MOST_CHANGES) return SHRUN_NOT_OURS;
    memcpy(g_state.saved_paths[g_state.change_count], g_state.path_buf, path_len);
    g_state.change_kind[g_state.change_count] = SHRUN_GONE;
    g_state.change_path[g_state.change_count] = (core_str_t){g_state.saved_paths[g_state.change_count], path_len};
    g_state.change_count++;
    g_state.word_index++;
    return SHRUN_DONE;
}

static shrun_answer shrun_words_rm_step(shrun_text *errors, size_t budget) {
    size_t left = budget != 0 ? budget : 1u;
    while (g_state.word_index < g_state.ask.count) {
        shrun_answer step = SHRUN_DONE;
        if (g_state.to_errors) {
            step = shrun_words_flush_error(errors, &left);
            if (step != SHRUN_DONE) return step;
            continue;
        }
        step = shrun_words_rm_one(g_state.ask.words[g_state.word_index]);
        if (step != SHRUN_DONE && step != SHRUN_MORE) return step;
    }
    return SHRUN_DONE;
}

static shrun_answer shrun_words_note_step(void) {
    g_state.text_len = 0;
    for (size_t index = 1; index < g_state.ask.count; index++) {
        core_str_t word = g_state.ask.words[index];
        if (index > 1u && g_state.text_len < sizeof g_state.text_buf) {
            g_state.text_buf[g_state.text_len] = ' ';
            g_state.text_len++;
        }
        if (word.len > sizeof g_state.text_buf - g_state.text_len) return SHRUN_NOT_OURS;
        if (word.len != 0) memcpy(g_state.text_buf + g_state.text_len, word.ptr, word.len);
        g_state.text_len += word.len;
    }
    g_state.change_kind[0] = SHRUN_NOTE;
    g_state.change_count = 1;
    return SHRUN_DONE;
}

static shrun_answer shrun_words_folder_step(void) {
    for (size_t index = 1; index < g_state.ask.count; index++) {
        size_t path_len = 0;
        if (!shrun_words_norm(&g_state.ask, g_state.ask.words[index], g_state.path_buf, &path_len)) return SHRUN_NOT_OURS;
        if (g_state.change_count >= SHRUN_WORDS_MOST_CHANGES) return SHRUN_NOT_OURS;
        memcpy(g_state.saved_paths[g_state.change_count], g_state.path_buf, path_len);
        g_state.change_kind[g_state.change_count] = SHRUN_FOLDER;
        g_state.change_path[g_state.change_count] = (core_str_t){g_state.saved_paths[g_state.change_count], path_len};
        g_state.change_count++;
    }
    return SHRUN_DONE;
}

static void shrun_words_begin(void *context, const shrun_ask *ask) {
    (void)context;
    memset(&g_state, 0, sizeof g_state);
    g_state.ask = *ask;
    g_state.kind = shrun_words_kind_of(ask->words[0]);
    g_state.word_index = 1;
    if (g_state.kind == SHRUN_WORDS_KIND_FALSE) g_state.exit_code = 1;
    if (g_state.kind == SHRUN_WORDS_KIND_FAIL) g_state.exit_code = 3;
}

static shrun_answer shrun_words_turn_more(size_t budget, shrun_text *output, shrun_text *errors) {
    if (g_state.kind == SHRUN_WORDS_KIND_UPPER) return shrun_words_pipe_text(output, budget, true, false);
    if (g_state.kind == SHRUN_WORDS_KIND_FIRST) return shrun_words_pipe_text(output, budget, false, true);
    if (g_state.kind == SHRUN_WORDS_KIND_RM) return shrun_words_rm_step(errors, budget);
    if (g_state.kind == SHRUN_WORDS_KIND_NOTE) return shrun_words_note_step();
    if (g_state.kind == SHRUN_WORDS_KIND_FOLDER) return shrun_words_folder_step();
    return SHRUN_NOT_OURS;
}

static shrun_answer shrun_words_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    (void)context;
    if (g_state.kind == SHRUN_WORDS_KIND_STOP) return SHRUN_NOT_OURS;
    if (g_state.kind == SHRUN_WORDS_KIND_TRUE || g_state.kind == SHRUN_WORDS_KIND_FALSE) return SHRUN_DONE;
    if (g_state.kind == SHRUN_WORDS_KIND_ECHO) return shrun_words_echo_step(output, budget);
    if (g_state.kind == SHRUN_WORDS_KIND_FAIL) return shrun_words_echo_step(errors, budget);
    if (g_state.kind == SHRUN_WORDS_KIND_CAT) return shrun_words_cat_step(output, errors, budget);
    if (g_state.kind == SHRUN_WORDS_KIND_COUNT) return shrun_words_count_step(output, budget);
    return shrun_words_turn_more(budget, output, errors);
}

static void shrun_words_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = g_state.exit_code;
    end->used_input = g_state.used_input;
    end->changes = g_state.change_count;
}

static bool shrun_words_change(void *context, size_t index, shrun_change *change) {
    (void)context;
    if (index >= g_state.change_count) return false;
    *change = (shrun_change){.kind = g_state.change_kind[index]};
    if (change->kind == SHRUN_NOTE) {
        change->content = (core_str_t){g_state.text_buf, g_state.text_len};
    } else {
        change->path = g_state.change_path[index];
        change->mode = TREEROWS_GONE;
    }
    return true;
}

static const shrun_tool g_tool = {NULL, shrun_words_begin, shrun_words_turn, shrun_words_end, shrun_words_change};

static const shrun_word g_words[] = {
    {{"echo", 4}, &g_tool, false},
    {{"cat", 3}, &g_tool, false},
    {{"true", 4}, &g_tool, false},
    {{"false", 5}, &g_tool, false},
    {{"count", 5}, &g_tool, false},
    {{"upper", 5}, &g_tool, false},
    {{"first", 5}, &g_tool, false},
    {{"fail", 4}, &g_tool, false},
    {{"rm", 2}, &g_tool, true},
    {{"stop", 4}, &g_tool, false},
    {{"note", 4}, &g_tool, true},
    {{"folder", 6}, &g_tool, true},
};

const shrun_word *shrun_words_table(bool extras, size_t *count) {
    *count = extras ? 12u : 10u;
    return g_words;
}

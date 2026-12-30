#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/shtext/tests/shtext_kit.h"

enum {
    FUZZ_HEAD = 2,
    FUZZ_SED_MAX = 100,
    FUZZ_INPUT_MAX = 64,
    FUZZ_CMDS = 4,
    FUZZ_WORDS = 10,
    FUZZ_RAW = 200,
    FUZZ_RAW_MOST = 8,
    FUZZ_WHOLE = 1 << 20,
    FUZZ_BUDGET = 16,
    FUZZ_MODEL_SPACE = 4096,
    FUZZ_MODEL_OUT = 65536,
    FUZZ_SCRIPT = 512
};

enum {
    ADR_NONE = 0,
    ADR_LINE = 1,
    ADR_LAST = 2,
    ADR_CHAR = 3,
    ADR_PLUS = 4
};

enum {
    ACT_PRINT = 0,
    ACT_DELETE,
    ACT_QUIT,
    ACT_NUM,
    ACT_ADD,
    ACT_INS,
    ACT_CHG,
    ACT_SUB_AB,
    ACT_DEL_BG,
    ACT_SUB_A2,
    ACT_DBL_BP,
    ACT_COUNT
};

typedef struct model_adr {
    uint8_t kind;
    uint8_t value;
} model_adr;

typedef struct model_cmd {
    model_adr first;
    model_adr second;
    bool negated;
    uint8_t action;
    bool open;
    bool closed;
    size_t end;
    bool waits;
} model_cmd;

typedef struct model_line {
    const char *ptr;
    size_t len;
    bool ended;
} model_line;

typedef struct model_ctx {
    char space[FUZZ_MODEL_SPACE];
    size_t space_len;
    char next_space[FUZZ_MODEL_SPACE];
    char out[FUZZ_MODEL_OUT];
    size_t out_len;
    bool held;
    bool ended;
    bool quit_now;
    bool gone;
    size_t number;
    bool is_last;
} model_ctx;

static const char *const g_commands[] = {"sed", "sort", "uniq", "cut", "tr", "tac", "rev", "paste"};

static const char *const g_vocabulary[] = {
    "-n", "-E", "-r", "-i", "-e", "-u", "-k1", "-k2,2n", "-k1r", "-h", "-t:", "-c", "-d", "-s", "-b", "-f1", "-f1-2", "-d:",
    "-d,", "--", "-", "p", "d", "q", "=", "1p", "2,4p", "$q", "1i x", "1a x", "1,2c C", "s/a/b/", "s/b*/x/g", "s/a/b/2",
    "s/a/b/p", "s/a/b/ig", "s/a/x\\ny/", "s/\\w/x/", "s/x)/y/", "s/a{/x/", "1d;2,3p", "2,3d;1,+1p", "a-z", "A-Z", "[:space:]",
    "[:lower:]", "[:upper:]", "[:digit:]", "abc", "ten", "no_end", "empty", "rows", "numbers", "sizes", "table", "twice",
    "words", "lib/one.txt", "nope",
};

static shtext_kit_said g_whole;
static shtext_kit_said g_pieces;
static model_cmd g_cmds[FUZZ_CMDS];
static model_line g_lines[FUZZ_INPUT_MAX + 2];
static char g_mapped[FUZZ_INPUT_MAX];
static char g_script[FUZZ_SCRIPT];
static model_ctx g_ctx;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static size_t next_byte(const uint8_t *data, size_t size, size_t *place) {
    if (*place >= size) return 0;
    size_t val = data[*place];
    *place += 1u;
    return val;
}

static void model_put(const char *ptr, size_t len) {
    if (g_ctx.held) {
        require(g_ctx.out_len < FUZZ_MODEL_OUT);
        g_ctx.out[g_ctx.out_len++] = '\n';
        g_ctx.held = false;
    }
    require(len <= FUZZ_MODEL_OUT - g_ctx.out_len);
    if (len != 0) memcpy(g_ctx.out + g_ctx.out_len, ptr, len);
    g_ctx.out_len += len;
}

static void model_show(void) {
    model_put(g_ctx.space, g_ctx.space_len);
    if (g_ctx.ended) {
        model_put("\n", 1);
    } else {
        g_ctx.held = true;
    }
}

static void model_put_num(size_t value) {
    char digits[16];
    size_t count = 0;
    while (value != 0) {
        digits[count++] = "0123456789"[value % 10u];
        value /= 10u;
    }
    char buf[17];
    size_t pos = 0;
    while (count != 0) buf[pos++] = digits[--count];
    buf[pos++] = '\n';
    model_put(buf, pos);
}

static bool model_has(char target) {
    return g_ctx.space_len != 0 && memchr(g_ctx.space, target, g_ctx.space_len) != NULL;
}

static bool model_at(model_adr adr) {
    if (adr.kind == ADR_LINE) return g_ctx.number == adr.value;
    if (adr.kind == ADR_LAST) return g_ctx.is_last;
    return model_has((char)adr.value);
}

static bool model_goes(model_cmd *cmd) {
    if (cmd->second.kind == ADR_LINE || cmd->second.kind == ADR_PLUS) {
        cmd->open = g_ctx.number < cmd->end;
    } else {
        cmd->open = !model_at(cmd->second);
    }
    cmd->closed = !cmd->open;
    return cmd->second.kind != ADR_LINE || g_ctx.number <= cmd->end;
}

static bool is_counted_adr(model_adr adr) {
    return adr.kind == ADR_LINE || adr.kind == ADR_PLUS;
}

static bool model_start_ok(const model_cmd *cmd) {
    if (cmd->first.kind == ADR_LINE) return !cmd->closed && g_ctx.number >= cmd->first.value;
    return model_at(cmd->first);
}

static bool model_open_state(const model_cmd *cmd) {
    if (is_counted_adr(cmd->second)) return g_ctx.number < cmd->end;
    if (cmd->second.kind == ADR_LAST) return !g_ctx.is_last;
    return cmd->second.kind == ADR_CHAR;
}

static bool model_begins(model_cmd *cmd) {
    if (!model_start_ok(cmd)) return false;
    if (cmd->second.kind == ADR_LINE) cmd->end = cmd->second.value;
    if (cmd->second.kind == ADR_PLUS) cmd->end = g_ctx.number + cmd->second.value;
    cmd->open = model_open_state(cmd);
    cmd->closed = !cmd->open;
    if (cmd->first.kind != ADR_LINE || cmd->second.kind != ADR_LINE) return true;
    return g_ctx.number <= cmd->end || g_ctx.number == cmd->first.value;
}

static bool model_applies(model_cmd *cmd) {
    if (cmd->first.kind == ADR_NONE) return true;
    if (cmd->second.kind == ADR_NONE) return model_at(cmd->first);
    return cmd->open ? model_goes(cmd) : model_begins(cmd);
}

static void model_sub_one(char from, const char *to, size_t to_len, size_t want) {
    size_t seen = 0;
    for (size_t idx = 0; idx < g_ctx.space_len; idx++) {
        if (g_ctx.space[idx] != from) continue;
        seen++;
        if (seen != want) continue;
        size_t tail = g_ctx.space_len - idx - 1u;
        require(idx + to_len + tail <= FUZZ_MODEL_SPACE);
        memcpy(g_ctx.next_space, g_ctx.space, idx);
        if (to_len != 0) memcpy(g_ctx.next_space + idx, to, to_len);
        if (tail != 0) memcpy(g_ctx.next_space + idx + to_len, g_ctx.space + idx + 1u, tail);
        g_ctx.space_len = idx + to_len + tail;
        memcpy(g_ctx.space, g_ctx.next_space, g_ctx.space_len);
        if (want == 1u && from == 'b' && to_len == 2u) model_show();
        return;
    }
}

static void model_del_all(char from) {
    size_t out = 0;
    for (size_t idx = 0; idx < g_ctx.space_len; idx++) {
        if (g_ctx.space[idx] != from) g_ctx.next_space[out++] = g_ctx.space[idx];
    }
    memcpy(g_ctx.space, g_ctx.next_space, out);
    g_ctx.space_len = out;
}

static void model_exec_swap(uint8_t action) {
    if (action == ACT_SUB_AB) model_sub_one('a', "b", 1, 1);
    else if (action == ACT_DEL_BG) model_del_all('b');
    else if (action == ACT_SUB_A2) model_sub_one('a', "ab", 2, 2);
    else if (action == ACT_DBL_BP) model_sub_one('b', "bb", 2, 1);
}

static void model_exec(model_cmd *cmd) {
    if (cmd->action == ACT_PRINT) model_show();
    else if (cmd->action == ACT_NUM) model_put_num(g_ctx.number);
    else if (cmd->action == ACT_ADD) cmd->waits = true;
    else if (cmd->action == ACT_INS) model_put("T\n", 2);
    else if (cmd->action == ACT_CHG) {
        if (cmd->negated || !cmd->open) model_put("T\n", 2);
        g_ctx.gone = true;
    } else if (cmd->action == ACT_DELETE) g_ctx.gone = true;
    else if (cmd->action == ACT_QUIT) g_ctx.quit_now = true;
    else model_exec_swap(cmd->action);
}

static void run_model_cmds(size_t cmd_count) {
    for (size_t idx = 0; idx < cmd_count; idx++) g_cmds[idx].waits = false;
    for (size_t idx = 0; idx < cmd_count; idx++) {
        if (model_applies(&g_cmds[idx]) == g_cmds[idx].negated) continue;
        model_exec(&g_cmds[idx]);
        if (g_ctx.gone || g_ctx.quit_now) break;
    }
}

static void run_model_line(size_t cmd_count, bool quiet, size_t line_index, size_t line_count) {
    const model_line *line = &g_lines[line_index];
    g_ctx.space_len = line->len;
    if (line->len != 0) memcpy(g_ctx.space, line->ptr, line->len);
    g_ctx.ended = line->ended;
    g_ctx.number = line_index + 1u;
    g_ctx.is_last = line_index + 1u == line_count;
    g_ctx.gone = false;
    run_model_cmds(cmd_count);
    if (!g_ctx.gone && !quiet) model_show();
    for (size_t idx = 0; idx < cmd_count; idx++) {
        if (g_cmds[idx].waits) model_put("T\n", 2);
    }
}

static void run_model(size_t cmd_count, bool quiet, size_t line_count) {
    memset(&g_ctx, 0, sizeof g_ctx);
    for (size_t idx = 0; idx < cmd_count; idx++) {
        g_cmds[idx].open = false;
        g_cmds[idx].closed = false;
    }
    for (size_t li = 0; li < line_count; li++) {
        run_model_line(cmd_count, quiet, li, line_count);
        if (g_ctx.quit_now) {
            if (g_ctx.held) model_put("", 0);
            break;
        }
    }
}

static void script_add(size_t *len, const char *text) {
    size_t add = strlen(text);
    require(add <= FUZZ_SCRIPT - *len);
    memcpy(g_script + *len, text, add);
    *len += add;
}

static void format_adr(size_t *len, model_adr adr) {
    char buf[4];
    if (adr.kind == ADR_LINE) {
        buf[0] = "0123456"[adr.value];
        buf[1] = 0;
        script_add(len, buf);
    } else if (adr.kind == ADR_LAST) {
        script_add(len, "$");
    } else if (adr.kind == ADR_CHAR) {
        script_add(len, adr.value == 'a' ? "/a/" : "/b/");
    } else if (adr.kind == ADR_PLUS) {
        buf[0] = '+';
        buf[1] = "0123"[adr.value];
        buf[2] = 0;
        script_add(len, buf);
    }
}

static void format_cmd(size_t *len, const model_cmd *cmd) {
    static const char *const acts[ACT_COUNT] = {
        "p", "d", "q", "=", "a T", "i T", "c T", "s/a/b/", "s/b//g", "s/a/ab/2", "s/b/&&/p",
    };
    format_adr(len, cmd->first);
    if (cmd->second.kind != ADR_NONE) {
        script_add(len, ",");
        format_adr(len, cmd->second);
    }
    if (cmd->negated) script_add(len, "!");
    script_add(len, acts[cmd->action]);
    script_add(len, "\n");
}

static model_adr decode_adr(size_t raw, bool allow_plus) {
    size_t pick = raw % (allow_plus ? 13u : 10u);
    if (pick == 0) return (model_adr){ADR_NONE, 0};
    if (pick <= 6u) return (model_adr){ADR_LINE, (uint8_t)pick};
    if (pick == 7u) return (model_adr){ADR_LAST, 0};
    if (pick == 8u) return (model_adr){ADR_CHAR, 'a'};
    if (pick == 9u) return (model_adr){ADR_CHAR, 'b'};
    return (model_adr){ADR_PLUS, (uint8_t)(pick - 10u)};
}

static size_t split_lines(size_t length) {
    size_t count = 0;
    size_t start = 0;
    for (size_t idx = 0; idx < length; idx++) {
        if (g_mapped[idx] == '\n') {
            g_lines[count++] = (model_line){g_mapped + start, idx - start, true};
            start = idx + 1u;
        }
    }
    if (start < length) g_lines[count++] = (model_line){g_mapped + start, length - start, false};
    return count;
}

static void compare_runs(void) {
    require(!g_whole.over && !g_pieces.over);
    require(g_whole.answer == SHTEXT_DONE || g_whole.answer == SHTEXT_NOT_OURS);
    require(g_whole.answer == g_pieces.answer);
    if (g_whole.answer == SHTEXT_NOT_OURS) return;
    require(g_whole.exit_code == 0 && g_pieces.exit_code == 0);
    require(g_whole.output_length == g_pieces.output_length);
    require(g_whole.errors_length == g_pieces.errors_length);
    require(memcmp(g_whole.output, g_pieces.output, g_whole.output_length) == 0);
    require(memcmp(g_whole.errors, g_pieces.errors, g_whole.errors_length) == 0);
}

static size_t build_commands(const uint8_t *data, size_t size, size_t *place, size_t cmd_count) {
    size_t script_len = 0;
    for (size_t idx = 0; idx < cmd_count; idx++) {
        size_t a1 = next_byte(data, size, place);
        size_t a2 = next_byte(data, size, place);
        size_t a3 = next_byte(data, size, place);
        model_cmd *cmd = &g_cmds[idx];
        memset(cmd, 0, sizeof *cmd);
        cmd->first = decode_adr(a1, false);
        cmd->action = (uint8_t)((a3 >> 1u) % ACT_COUNT);
        cmd->negated = (a3 & 1u) != 0;
        if (cmd->first.kind != ADR_NONE && cmd->action != ACT_QUIT && (a2 % 3u) == 0) {
            cmd->second = decode_adr(a2 / 3u + 1u, true);
            if (cmd->second.kind == ADR_NONE) cmd->second = (model_adr){ADR_LINE, 2};
        }
        format_cmd(&script_len, cmd);
    }
    return script_len;
}

static size_t map_input(const uint8_t *data, size_t size, size_t *place) {
    size_t in_len = 0;
    while (*place < size && in_len < FUZZ_INPUT_MAX) {
        size_t raw = next_byte(data, size, place) % 3u;
        g_mapped[in_len++] = raw == 0 ? 'a' : (raw == 1u ? 'b' : '\n');
    }
    return in_len;
}

static void run_sed_fuzz_call(bool quiet, size_t script_len, size_t in_len, size_t head) {
    core_str_t words[3];
    size_t word_count = 0;
    words[word_count++] = core_str_from_cstr("sed");
    if (quiet) words[word_count++] = core_str_from_cstr("-n");
    words[word_count++] = (core_str_t){g_script, script_len};
    shtext_call call = {
        .words = words,
        .count = word_count,
        .input = {g_mapped, in_len},
        .place = {"/tree", 5},
        .tree = shtext_kit_port(),
        .memory = shtext_kit_memory(),
        .matcher = shtext_kit_matcher(),
    };
    require(shtext_kit_open());
    shtext_kit_call(&call, FUZZ_WHOLE, SHTEXT_KIT_ROOM, &g_whole);
    shtext_kit_call(&call, FUZZ_BUDGET + head, 1u + head % FUZZ_RAW_MOST, &g_pieces);
}

static void fuzz_sed_model(const uint8_t *data, size_t size) {
    size_t place = 1;
    size_t head = next_byte(data, size, &place);
    size_t cmd_count = 1u + (head % FUZZ_CMDS);
    bool quiet = (head & 4u) != 0;
    size_t script_len = build_commands(data, size, &place, cmd_count);
    size_t in_len = map_input(data, size, &place);
    run_model(cmd_count, quiet, split_lines(in_len));
    run_sed_fuzz_call(quiet, script_len, in_len, head);
    compare_runs();
    require(g_whole.answer == SHTEXT_DONE);
    require(g_whole.output_length == g_ctx.out_len);
    require(memcmp(g_whole.output, g_ctx.out, g_ctx.out_len) == 0);
}

static size_t read_word(const uint8_t *data, size_t size, core_str_t *word) {
    if (data[0] < FUZZ_RAW) {
        *word = core_str_from_cstr(g_vocabulary[data[0] % (sizeof g_vocabulary / sizeof g_vocabulary[0])]);
        return 1;
    }
    size_t length = data[0] % FUZZ_RAW_MOST;
    if (length > size - 1u) length = size - 1u;
    *word = (core_str_t){(const char *)data + 1, length};
    return length + 1u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    if (data[0] < FUZZ_SED_MAX) {
        fuzz_sed_model(data, size);
        return 0;
    }
    core_str_t words[FUZZ_WORDS];
    shtext_call call = {
        .words = words,
        .place = {"/tree", 5},
        .tree = shtext_kit_port(),
        .memory = shtext_kit_memory(),
        .matcher = shtext_kit_matcher(),
    };
    size_t place = FUZZ_HEAD;
    call.input = (core_str_t){(const char *)data, size};
    words[0] = core_str_from_cstr(g_commands[data[0] % (sizeof g_commands / sizeof g_commands[0])]);
    call.count = 1;
    while (place < size && call.count < FUZZ_WORDS) {
        place += read_word(data + place, size - place, &words[call.count]);
        call.count++;
    }
    require(shtext_kit_open());
    shtext_kit_call(&call, FUZZ_WHOLE, SHTEXT_KIT_ROOM, &g_whole);
    shtext_kit_call(&call, FUZZ_BUDGET + data[1], 1u + data[1] % FUZZ_RAW_MOST, &g_pieces);
    compare_runs();
    return 0;
}

#include <stdio.h>
#include <string.h>

#include "lib/io/gitrun/gitrun.h"

static gitrun try_git;
static char try_output[GITRUN_OUTPUT_BYTES];
static char try_message[GITRUN_MESSAGE_BYTES + 2];

static void load_id(gitrun_id *out_id, const char *text) {
    size_t length = strlen(text);
    memset(out_id, 0, sizeof *out_id);
    if (length > GITRUN_ID_BYTES) {
        out_id->hex[0] = '?';
        return;
    }
    memcpy(out_id->hex, text, length);
}

static bool parse_seconds(const char *text, uint64_t *seconds_out) {
    uint64_t value = 0u;
    if (text[0] == '\0') {
        return false;
    }
    for (size_t index = 0u; text[index] != '\0'; index++) {
        unsigned char byte = (unsigned char)text[index];
        if (byte < '0' || byte > '9') {
            return false;
        }
        uint64_t digit = byte - '0';
        if (value > (UINT64_MAX - digit) / 10u) {
            *seconds_out = UINT64_MAX;
            return true;
        }
        value = value * 10u + digit;
    }
    *seconds_out = value;
    return true;
}

static const char *result_word(gitrun_result result) {
    static const char *const words[] = {
        "ok",
        "conflict",
        "said-no",
        "strange-answer",
        "not-a-repository",
        "too-late",
        "too-much-output",
        "could-not-start",
        "refused",
    };
    return words[result];
}

static void print_result(gitrun_result result) {
    if (result == GITRUN_OK || result == GITRUN_CONFLICT) {
        (void)printf("%s\n", result_word(result));
        return;
    }
    (void)printf("%s %d\n", result_word(result), (int)gitrun_code(&try_git));
}

static int run_tree(int argc, char **argv) {
    gitrun_id input_id;
    gitrun_id tree_id;
    if (argc != 5) {
        return 2;
    }
    load_id(&input_id, argv[4]);
    gitrun_result result = gitrun_tree_of(&try_git, &input_id, &tree_id);
    print_result(result);
    if (result == GITRUN_OK) {
        (void)printf("%s\n", tree_id.hex);
    }
    return 0;
}

static int run_name(int argc, char **argv) {
    gitrun_id out_id;
    if (argc != 5) {
        return 2;
    }
    gitrun_result result = gitrun_id_of(&try_git, core_str_from_cstr(argv[4]), &out_id);
    print_result(result);
    if (result == GITRUN_OK) {
        (void)printf("%s\n", out_id.hex);
    }
    return 0;
}

static int run_before(int argc, char **argv) {
    gitrun_id older;
    gitrun_id newer;
    bool before = false;
    if (argc != 6) {
        return 2;
    }
    load_id(&older, argv[4]);
    load_id(&newer, argv[5]);
    gitrun_result result = gitrun_is_before(&try_git, &older, &newer, &before);
    print_result(result);
    if (result == GITRUN_OK) {
        (void)printf("%s\n", before ? "yes" : "no");
    }
    return 0;
}

static void print_joined(gitrun_result result, gitrun_joined *joined) {
    core_str_t path = {NULL, 0u};
    print_result(result);
    if (result != GITRUN_OK && result != GITRUN_CONFLICT) {
        return;
    }
    (void)printf("%s\n", joined->tree.hex);
    while (gitrun_next_path(&joined->paths, &path)) {
        (void)fwrite(path.ptr, 1u, path.len, stdout);
        (void)putchar('\n');
    }
}

static int run_join(int argc, char **argv) {
    gitrun_id ours;
    gitrun_id theirs;
    gitrun_id ancestor;
    gitrun_joined joined;
    if (argc != 6 && argc != 7) {
        return 2;
    }
    load_id(&ours, argv[4]);
    load_id(&theirs, argv[5]);
    if (argc == 7) {
        load_id(&ancestor, argv[6]);
    }
    gitrun_join_order order = {.ours = &ours, .theirs = &theirs, .ancestor = argc == 7 ? &ancestor : NULL};
    print_joined(gitrun_join(&try_git, &order, &joined), &joined);
    return 0;
}

static int run_lay(int argc, char **argv) {
    gitrun_id tree_id;
    if (argc != 6) {
        return 2;
    }
    load_id(&tree_id, argv[4]);
    print_result(gitrun_lay(&try_git, &tree_id, argv[5]));
    return 0;
}

static core_str_t read_stdin_message(void) {
    size_t length = fread(try_message, 1u, sizeof try_message, stdin);
    return (core_str_t){try_message, length};
}

static void print_id_result(gitrun_result result, const gitrun_id *out_id) {
    print_result(result);
    if (result == GITRUN_OK) {
        (void)printf("%s\n", out_id->hex);
    }
}

static int run_commit(int argc, char **argv) {
    gitrun_id tree_id;
    gitrun_id parent_id;
    gitrun_id out_id;
    uint64_t seconds = 0u;
    if (argc != 9 || !parse_seconds(argv[8], &seconds)) {
        return 2;
    }
    load_id(&tree_id, argv[4]);
    load_id(&parent_id, argv[5]);
    gitrun_commit_order order = {
        &tree_id, &parent_id, core_str_from_cstr(argv[6]),
        core_str_from_cstr(argv[7]), seconds, read_stdin_message(),
    };
    print_id_result(gitrun_commit(&try_git, &order, &out_id), &out_id);
    return 0;
}

static int run_move(int argc, char **argv) {
    gitrun_id from_id;
    gitrun_id into_id;
    if (argc != 7) {
        return 2;
    }
    load_id(&from_id, argv[5]);
    load_id(&into_id, argv[6]);
    gitrun_move_order order = {.name = core_str_from_cstr(argv[4]), .from = &from_id, .into = &into_id};
    print_result(gitrun_move(&try_git, &order));
    return 0;
}

static int dispatch(int argc, char **argv) {
    const char *what = argv[3];
    if (strcmp(what, "tree") == 0) return run_tree(argc, argv);
    if (strcmp(what, "name") == 0) return run_name(argc, argv);
    if (strcmp(what, "before") == 0) return run_before(argc, argv);
    if (strcmp(what, "join") == 0) return run_join(argc, argv);
    if (strcmp(what, "lay") == 0) return run_lay(argc, argv);
    if (strcmp(what, "commit") == 0) return run_commit(argc, argv);
    if (strcmp(what, "move") == 0) return run_move(argc, argv);
    return 2;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        return 2;
    }
    gitrun_setup setup = {
        .program = argv[1], .home = argv[2],
        .output = try_output, .output_bytes = sizeof try_output,
        .time_ms = GITRUN_TIME_MS,
    };
    if (!gitrun_open(&try_git, &setup)) {
        return 2;
    }
    return dispatch(argc, argv);
}

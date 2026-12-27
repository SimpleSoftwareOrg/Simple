#include <stdio.h>
#include <string.h>

#include "tools/landmove/landmove.h"

enum { EXIT_MOVED = 0, EXIT_NO_ANSWER = 1, EXIT_RESULT_BASE = 10 };

static landmove_room main_room;
static landfit_git_state main_git;
static char main_text[LANDORDER_STORE_BYTES];
static char main_home[GITRUN_PATH_BYTES + 1];

typedef struct landmove_words {
    const char *git;
    const char *list;
    const char *order;
} landmove_words;

static bool take_flag(const char *flag, const char *value, landmove_words *taken) {
    if (strcmp(flag, "--git") == 0) {
        taken->git = value;
        return true;
    }
    if (strcmp(flag, "--protected") != 0) return false;
    taken->list = value;
    return value[0] != '\0' && strlen(value) <= LANDMOVE_LIST_PATH_BYTES;
}

static bool take_words(int count, char **words, landmove_words *taken) {
    *taken = (landmove_words){.git = "/usr/bin/git"};
    if (count < 2 || count % 2 != 0) return false;
    for (int index = 1; index + 1 < count; index += 2) {
        if (!take_flag(words[index], words[index + 1], taken)) return false;
    }
    taken->order = words[count - 1];
    return taken->list != NULL;
}

static int no_answer(const char *text) {
    (void)fprintf(stderr, "landmove: %s\n", text);
    return EXIT_NO_ANSWER;
}

static bool load_order(const char *path, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return false;
    size_t length = fread(main_text, 1u, sizeof main_text, file);
    bool good = ferror(file) == 0;
    *text = (core_str_t){main_text, length};
    return fclose(file) == 0 && good && length <= LANDORDER_BYTES;
}

static int give_answer(void) {
    core_buf_t into;
    uint32_t result = main_room.answer.content.moved.result;
    (void)core_buf_init(&into, main_text, sizeof main_text);
    if (landorder_write(&into, &main_room.answer) != LANDORDER_FINE) return no_answer("cannot write the answer");
    core_str_t text = core_buf_str(&into);
    if (fwrite(text.ptr, 1u, text.len, stdout) != text.len || fflush(stdout) != 0) return no_answer("cannot write the answer");
    if (result == LANDORDER_MOVED_MOVED || result == LANDORDER_MOVED_WAS_DONE) return EXIT_MOVED;
    return EXIT_RESULT_BASE + (int)result;
}

static int run_order(const landmove_words *words) {
    landfit_options options = {.git_program = words->git};
    if (main_room.answer.content.moved.result != 0u) return give_answer();
    bool opens = landfit_copy_repo_path(main_room.order.content.move.repository, main_home) && landfit_git_init(&main_git, &options, main_home);
    if (!opens) return no_answer("the path of git must begin with / and have at most 1000 bytes");
    if (!landmove_run(&main_room, landmove_git_table(), &main_git)) return no_answer("git stopped answering, give the same order again");
    return give_answer();
}

int main(int count, char **words) {
    landmove_words taken;
    core_str_t text;
    if (!take_words(count, words, &taken)) return no_answer("usage: landmove [--git PROGRAM] --protected PATH ORDER_FILE");
    if (!load_order(taken.order, &text)) return no_answer("cannot read the order, or it has more than 262144 bytes");
    main_room.list_path = taken.list;
    if (!landmove_read(&main_room, text)) return no_answer("cannot take the digest of the order");
    return run_order(&taken);
}

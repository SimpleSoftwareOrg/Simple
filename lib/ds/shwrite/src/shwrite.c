#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

typedef struct shwrite_word {
    const char *name;
    bool own;
    bool (*run)(shwrite_work *work);
} shwrite_word;

static const shwrite_word g_words[] = {
    {"write", true, shwrite_run_write},
    {"replace", true, shwrite_run_replace},
    {"patch", true, shwrite_run_patch},
    {"tee", false, shwrite_run_tee},
    {"rm", false, shwrite_run_remove},
    {"mv", false, shwrite_run_move},
    {"cp", false, shwrite_run_copy},
    {"mkdir", false, shwrite_run_mkdir},
    {"touch", false, shwrite_run_touch},
    {"chmod", false, shwrite_run_chmod},
};

static const shwrite_word *word_of(core_str_t name) {
    for (size_t index = 0; index < sizeof g_words / sizeof g_words[0]; index++) {
        if (shwrite_is(name, g_words[index].name)) return &g_words[index];
    }
    return NULL;
}

bool shwrite_knows(core_str_t word) {
    return word_of(word) != NULL;
}

static void work_begin(shwrite_work *work, const shwrite_call *call, shwrite_list *list, shwrite_said *said) {
    list->count = 0;
    list->passes_on = false;
    (void)core_buf_init(&list->made, list->room, sizeof list->room);
    said->exit_code = 0;
    said->length = 0;
    said->text[0] = '\0';
    work->call = call;
    work->list = list;
    work->said = said;
    work->name = call->count != 0 ? call->words[0] : (core_str_t){"", 0};
    work->own = false;
    work->answer = SHWRITE_DONE;
    (void)core_buf_init(&work->text, said->text, sizeof said->text);
}

static shwrite_answer work_finish(shwrite_work *work) {
    if (work->answer != SHWRITE_DONE) work->list->count = 0;
    return work->answer;
}

static bool call_fits(shwrite_work *work) {
    if (work->call->count > SHWRITE_WORDS) return shwrite_other_text(work, "more than 4,096 words");
    return work->call->input.len > SHWRITE_INPUT ? shwrite_refuse(work, "more than 16 MiB") : true;
}

shwrite_answer shwrite_run(const shwrite_call *call, shwrite_list *list, shwrite_said *said) {
    shwrite_work work = {0};
    work_begin(&work, call, list, said);
    const shwrite_word *word = call->count != 0 ? word_of(call->words[0]) : NULL;
    if (word != NULL) work.own = word->own;
    const bool ready = word == NULL ? shwrite_other(&work) : call_fits(&work) && word->run(&work);
    if (ready) (void)shwrite_settle(&work);
    return work_finish(&work);
}

static bool store_content(shwrite_work *work, const shwrite_save *save, const treerows_row *old_row, shwrite_change *change) {
    size_t start = core_buf_len(&work->list->made);
    core_str_t prior = {NULL, 0};
    if (save->append && old_row != NULL) {
        if (!shwrite_read_bytes(work, change->path, old_row, &prior)) return false;
        core_buf_put_str(&work->list->made, prior);
        core_buf_put_str(&work->list->made, save->content);
        if (core_buf_overflow(&work->list->made)) return shwrite_refuse(work, "more than 16 MiB");
        change->content = shwrite_made_from(work->list, start);
    } else {
        change->content = save->content;
    }
    change->mode = old_row != NULL ? old_row->mode : TREEROWS_PLAIN;
    return true;
}

static bool store_check(shwrite_work *work, const shwrite_save *save, core_str_t *path, treerows_entry *entry) {
    if (save->content.len > SHWRITE_INPUT) return shwrite_refuse(work, "more than 16 MiB");
    if (!shwrite_path(work, save->path, path)) return false;
    if (path->len == 0) return shwrite_other(work);
    uint8_t found = shwrite_look(work, *path, entry);
    if (found == SHWRITE_LOOK_FOLDER) return shwrite_refuse_path(work, *path, " is a folder");
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) {
        return shwrite_other_path(work, *path, " leads through a link or another repository");
    }
    return true;
}

shwrite_answer shwrite_store(const shwrite_call *call, const shwrite_save *save, shwrite_list *list, shwrite_said *said) {
    shwrite_work work = {0};
    core_str_t path = {0};
    treerows_entry entry = {0};
    work_begin(&work, call, list, said);
    if (!store_check(&work, save, &path, &entry)) return work_finish(&work);
    shwrite_change *change = shwrite_add(&work, SHWRITE_FILE, path);
    if (change != NULL && store_content(&work, save, entry.row, change)) (void)shwrite_settle(&work);
    return work_finish(&work);
}

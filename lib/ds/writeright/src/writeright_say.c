#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/writeright/writeright.h"

static const char *const kind_names[] = {"", "build rules", "the toolchain", "shared headers", "the checks", "permanent events"};

static void put(core_buf_t *words, const char *text) {
    core_buf_put_str(words, core_str_from_cstr(text));
}

static bool kind_known(writeright_kind kind) {
    return kind >= WRITERIGHT_BUILD && kind <= WRITERIGHT_EVENTS;
}

static void say_no_table(core_buf_t *words) {
    put(words, "The list of closed folders cannot be read, so nothing may be written. Tell the lead.");
}

static void say_bad_path(core_buf_t *words) {
    put(words, "This is not a path of the tree. Write it from the root of the repository, without \"/\" at the start or the end, "
               "without an empty part, \".\", \"..\", \"*\" or control characters.");
}

static void say_folder(const writeright_answer *answer, const char *middle, core_buf_t *words) {
    core_buf_put_str(words, answer->folder);
    put(words, middle);
    put(words, kind_names[answer->kind]);
}

static void say_closed(const writeright_answer *answer, core_buf_t *words) {
    say_folder(answer, " is closed: ", words);
    put(words, ". A task with a folder above it does not open it. Ask the lead for a task of its own with the subject ");
    core_buf_put_str(words, answer->folder);
    put(words, ".");
}

static void say_taken(const writeright_answer *answer, core_buf_t *words) {
    say_folder(answer, " is closed: ", words);
    put(words, ". Another open task has it as its subject. Wait until that task has ended, then ask the lead.");
}

static void say_holds(const writeright_answer *answer, core_buf_t *words) {
    say_folder(answer, " holds a closed folder: ", words);
    put(words, ". It is never written, moved or deleted as a whole. Name each file that changes.");
}

static void say_about_folder(const writeright_answer *answer, core_buf_t *words) {
    if (!kind_known(answer->kind)) {
        say_no_table(words);
    } else if (answer->verdict == WRITERIGHT_CLOSED) {
        say_closed(answer, words);
    } else if (answer->verdict == WRITERIGHT_TAKEN) {
        say_taken(answer, words);
    } else {
        say_holds(answer, words);
    }
}

void writeright_say(const writeright_answer *answer, core_buf_t *words) {
    switch (answer->verdict) {
        case WRITERIGHT_YES: return;
        case WRITERIGHT_BAD_PATH: say_bad_path(words); return;
        case WRITERIGHT_NOT_YOURS:
            put(words, "This lies outside the folders of your task. If it must change, ask the lead for a task that names its folder.");
            return;
        case WRITERIGHT_CLOSED:
        case WRITERIGHT_TAKEN:
        case WRITERIGHT_HOLDS: say_about_folder(answer, words); return;
        case WRITERIGHT_NO_TABLE:
        default: say_no_table(words); return;
    }
}

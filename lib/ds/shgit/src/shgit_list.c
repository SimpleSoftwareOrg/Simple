#include "lib/ds/shgit/src/shgit_internal.h"

static const char *status_label(const shgit_file *file) {
    char letter = shgit_status_letter(file);
    if (letter == 'A') return "\tnew file:   ";
    if (letter == 'D') return "\tdeleted:    ";
    if (letter == 'T') return "\ttypechange: ";
    return "\tmodified:   ";
}

static void put_status_head(shgit_run *run) {
    shgit_put(run, run->call.title);
    shgit_put_word(run, "\n");
    if (run->call.memory->count == 0) {
        shgit_put_word(run, "nothing to commit, working tree clean\n");
        run->stage = SHGIT_END;
        return;
    }
    shgit_put_word(run, "Changes against the version (git add is not needed):\n");
    run->in_body = true;
}

static void put_status_long(shgit_run *run) {
    const shgit_file *file;
    core_str_t name;
    if (!run->in_body) {
        put_status_head(run);
        return;
    }
    if (run->at >= run->call.memory->count) {
        shgit_put_word(run, "\nTo land them: ws done MESSAGE\n");
        run->stage = SHGIT_END;
        return;
    }
    file = shgit_file_at(run, run->at);
    run->at++;
    name = shgit_shown(run, 0, core_str_from_cstr(""), (core_str_t){file->path, file->length});
    shgit_put_word(run, status_label(file));
    shgit_put(run, name);
    shgit_put_word(run, "\n");
}

static void put_short_prefix(shgit_run *run, char letter) {
    enum { LETTER, GAP, SECOND_GAP, STATUS_SIGNS, NAMES_SIGNS = GAP + 1 };
    run->scratch[LETTER] = letter;
    if (run->ask.verb == SHGIT_STATUS) {
        run->scratch[GAP] = ' ';
        run->scratch[SECOND_GAP] = ' ';
        shgit_put(run, (core_str_t){run->scratch, STATUS_SIGNS});
        return;
    }
    run->scratch[GAP] = '\t';
    shgit_put(run, (core_str_t){run->scratch, NAMES_SIGNS});
}

static void put_short_row(shgit_run *run, const shgit_file *file) {
    core_str_t name = shgit_shown(run, 0, core_str_from_cstr(""), (core_str_t){file->path, file->length});
    if (!(run->ask.verb == SHGIT_DIFF && run->ask.look == SHGIT_NAMES)) {
        put_short_prefix(run, shgit_status_letter(file));
    }
    shgit_put(run, name);
    shgit_put_word(run, "\n");
}

void shgit_list_step(shgit_run *run) {
    const shgit_file *file;
    if (run->ask.verb == SHGIT_STATUS && run->ask.look == SHGIT_WHOLE) {
        put_status_long(run);
        return;
    }
    if (run->at >= run->call.memory->count) {
        run->stage = SHGIT_END;
        return;
    }
    file = shgit_file_at(run, run->at);
    run->at++;
    put_short_row(run, file);
}

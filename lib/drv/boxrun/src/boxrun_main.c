#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxrun/src/boxrun_parts.h"

enum { BOXRUN_WORD_AT = 1, BOXRUN_FOLDER_AT, BOXRUN_KEY_AT, BOXRUN_WORDS };

static boxrun boxrun_now;

static bool boxrun_read_key(attemptfile_key *key, const char *word) {
    char name[ATTEMPTFILE_NAME_BYTES];
    attemptfile_kind kind = ATTEMPTFILE_NONE;
    core_buf_t text;
    CORE_BUF_START(&text, name);
    core_buf_put_str(&text, core_str_from_cstr(word));
    core_buf_put_str(&text, core_str_from_cstr(".spec"));
    return !core_buf_overflow(&text) && attemptfile_name_read(core_buf_str(&text), key, &kind);
}

static boxrun_word boxrun_read_word(const char *word) {
    static const char *const names[] = {NULL, "start", "stay", "settle"};
    for (boxrun_word place = BOXRUN_START; place <= BOXRUN_SETTLE; place++) {
        if (strcmp(word, names[place]) == 0) {
            return place;
        }
    }
    return BOXRUN_NONE;
}

bool boxrun_read_call(boxrun *run, int32_t count, char *const *words) {
    if (words == NULL || count != BOXRUN_WORDS) {
        return false;
    }
    run->word = boxrun_read_word(words[BOXRUN_WORD_AT]);
    run->folder = words[BOXRUN_FOLDER_AT];
    return run->word != BOXRUN_NONE && run->folder[0] == '/' && boxrun_read_key(&run->key, words[BOXRUN_KEY_AT]);
}

int32_t boxrun_main(int32_t count, char *const *words) {
    int32_t code;
    if (!boxrun_read_call(&boxrun_now, count, words)) {
        return BOXRUN_WRONG_CALL;
    }
    if (boxrun_now.word != BOXRUN_STAY) {
        return boxrun_detach(&boxrun_now);
    }
    if (!boxrun_own_signals()) {
        return BOXRUN_NO_PORTS;
    }
    boxrun_forget_environment();
    code = boxrun_begin(&boxrun_now);
    return code == BOXRUN_OK ? boxrun_turns(&boxrun_now) : code;
}

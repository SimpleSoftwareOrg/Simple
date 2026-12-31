#include <string.h>

#include "lib/drv/boxcall/src/boxcall_parts.h"
#include "lib/fmt/boxorder/boxorder.h"

enum { BOXCALL_ORDER_MODE = 0600 };

static const char boxcall_spec_ending[] = ".spec";
static const char *const boxcall_words[] = {"start", "settle"};

static boxcall_answer boxcall_when_free(boxcall_fact started, boxcall_fact closed) {
    if (started != BOXCALL_NO) {
        return started == BOXCALL_YES ? BOXCALL_SETTLE : BOXCALL_UNKNOWN;
    }
    if (closed != BOXCALL_NO) {
        return closed == BOXCALL_YES ? BOXCALL_NEVER : BOXCALL_UNKNOWN;
    }
    return BOXCALL_MAY_START;
}

static boxcall_fact boxcall_try(boxcall *call, const attemptfile_key *key) {
    boxcall_fact is_free = boxcall_take(call, key);
    if (is_free == BOXCALL_YES) {
        boxcall_release(call);
    }
    return is_free;
}

boxcall_answer boxcall_look(boxcall *call, const attemptfile_key *key, attemptfile_end *end) {
    boxcall_fact is_free = boxcall_try(call, key);
    boxcall_fact closed = boxcall_is_closed(call, key);
    boxcall_fact started = boxcall_started(call, key);
    boxcall_fact ended = boxcall_ended(call, key, end);
    if (ended != BOXCALL_NO) {
        return ended == BOXCALL_YES ? BOXCALL_ENDED : BOXCALL_UNKNOWN;
    }
    if (is_free != BOXCALL_YES) {
        return is_free == BOXCALL_NO ? BOXCALL_WAIT : BOXCALL_UNKNOWN;
    }
    return boxcall_when_free(started, closed);
}

bool boxcall_order(const boxcall *call, const attemptfile_key *key, boxcall_word word) {
    char name[ATTEMPTFILE_NAME_BYTES];
    if (!attemptfile_name_write(name, key, ATTEMPTFILE_SPEC)) {
        return false;
    }
    name[strlen(name) - strlen(boxcall_spec_ending)] = '\0';
    call->runner.run(call->runner.ctx, boxcall_words[word], name);
    return true;
}

bool boxcall_stop(const boxcall *call, const attemptfile_key *key) {
    char name[BOXORDER_NAME_BYTES];
    return boxorder_name(name, key, BOXORDER_STOP)
           && call->files.ops->replace(call->files.ctx, core_str_from_cstr(name), (ports_bytes_t){"", 0}, BOXCALL_ORDER_MODE) == PORTS_KFS_OK;
}

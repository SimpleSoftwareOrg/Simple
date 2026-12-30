#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { ANSWER_MODE = 0600 };

static const char ANSWER_FILE[] = "application";
static const char ENDED_TWICE[] = "the program ended twice with this application";
static char text[ROOTANSWER_TEXT_BYTES];

static const char *answer_read(rootanswer *answer, const ports_kfs_t *data) {
    size_t length = 0;
    ports_kfs_err_t result = data->ops->read_all(data->ctx, core_str_from_cstr(ANSWER_FILE), text, sizeof text, &length);
    if (result == PORTS_KFS_E_NOT_FOUND) return NULL;
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return "the file application in the data directory cannot be read";
    if (result == PORTS_KFS_OK && rootanswer_read((core_str_t){text, length}, answer)) return NULL;
    return "the file application in the data directory is damaged; it may name a place in the event file that has to be put back";
}

static bool is_open(const rootanswer *answer) {
    return answer->state == ROOTANSWER_TRYING || answer->state == ROOTANSWER_SERVING;
}

static uint64_t handled(const rootanswer *answer) {
    return is_open(answer) && answer->number > 0 ? answer->number - 1u : answer->number;
}

const char *rootload_answer_load(rootload_next *next, const ports_kfs_t *data) {
    rootanswer *answer = &next->answer;
    const char *refusal;
    memset(answer, 0, sizeof *answer);
    refusal = answer_read(answer, data);
    if (refusal != NULL) return refusal;
    if (handled(answer) < answer->number && answer->tries >= ROOTLOAD_TRIES) {
        rootload_refuse(next, ENDED_TWICE);
        rootload_answered(next, ROOTANSWER_REFUSED, ENDED_TWICE);
    }
    next->place.after = handled(answer);
    return NULL;
}

bool rootload_answer_keep(rootload_next *next, const ports_kfs_t *data) {
    core_buf_t line;
    core_str_t whole;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    rootanswer_write(&next->answer, &line);
    whole = core_buf_str(&line);
    if (data->ops->replace(data->ctx, core_str_from_cstr(ANSWER_FILE), whole.ptr, whole.len, ANSWER_MODE) != PORTS_KFS_OK) return false;
    next->unwritten = false;
    return true;
}

void rootload_answered(rootload_next *next, rootanswer_state state, const char *sentence) {
    next->answer.state = state;
    rootanswer_say(&next->answer, sentence);
    next->unwritten = true;
}

static bool names(const rootload *file, const char *hex) {
    return hex[0] != '\0' && core_str_starts_with(core_str_from_cstr(file->order.name), core_str_from_cstr(hex));
}

bool rootload_try_back(rootload_next *next, const ports_kfs_t *data) {
    if (!next->counted || !is_open(&next->answer)) return true;
    next->counted = false;
    next->answer.tries--;
    return rootload_answer_keep(next, data);
}

bool rootload_is_way_back(const rootload_next *next, const rootload *file) {
    return names(file, next->answer.running);
}

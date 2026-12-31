#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/drv/rootplan/src/rootplan_internal.h"

enum { FILE_MODE = 0600, MARK_BYTES = 72 };

static const char ANSWER_FILE[] = "application";
static const char MARK_FILE[] = "application.try";
static char text[ROOTANSWER_TEXT_BYTES];

_Static_assert((int)MARK_BYTES < (int)ROOTANSWER_TEXT_BYTES, "a mark fits where an answer fits");

static bool number_until(core_str_t *rest, const char *end, uint64_t *number) {
    core_str_t digits;
    return core_str_split_once(*rest, core_str_from_cstr(end), &digits, rest) && core_parse_u64(digits, number);
}

static bool mark_read(const ports_kfs_t *data, rootplan_mark *mark) {
    size_t length = 0;
    core_str_t rest;
    if (data->ops->read_all(data->ctx, core_str_from_cstr(MARK_FILE), (ports_room_t){text, MARK_BYTES}, &length) != PORTS_KFS_OK) return false;
    rest = (core_str_t){text, length};
    if (!number_until(&rest, " ", &mark->number) || !number_until(&rest, " ", &mark->tries)) return false;
    return number_until(&rest, "\n", &mark->ends) && rest.len == 0;
}

static rootplan_loaded answer_read(const ports_kfs_t *data, rootanswer *answer) {
    size_t length = 0;
    const ports_kfs_err_t result = data->ops->read_all(data->ctx, core_str_from_cstr(ANSWER_FILE), (ports_room_t){text, sizeof text}, &length);
    if (result == PORTS_KFS_E_NOT_FOUND) return ROOTPLAN_LOADED;
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return ROOTPLAN_UNREAD;
    return result == PORTS_KFS_OK && rootanswer_read((core_str_t){text, length}, answer) ? ROOTPLAN_LOADED : ROOTPLAN_DAMAGED;
}

rootplan_loaded rootplan_load(rootplan *plan, const ports_kfs_t *data) {
    static rootanswer answer;
    rootplan_mark mark;
    rootplan_loaded loaded;
    memset(&answer, 0, sizeof answer);
    loaded = answer_read(data, &answer);
    if (loaded == ROOTPLAN_LOADED) rootplan_open(plan, &answer, mark_read(data, &mark) ? &mark : NULL);
    return loaded;
}

static ports_kfs_err_t write_whole(const ports_kfs_t *data, const char *name, const core_buf_t *line) {
    const core_str_t whole = core_buf_str(line);
    return data->ops->replace(data->ctx, core_str_from_cstr(name), (ports_bytes_t){whole.ptr, whole.len}, FILE_MODE);
}

bool rootplan_keep(rootplan *plan, const ports_kfs_t *data) {
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    rootanswer_write(&plan->answer, &line);
    if (core_buf_overflow(&line) || write_whole(data, ANSWER_FILE, &line) != PORTS_KFS_OK) return false;
    plan->unwritten = false;
    return true;
}

bool rootplan_begins(rootplan *plan, const ports_kfs_t *data, const rootanswer_place *place) {
    const rootanswer_place before = plan->answer.begun;
    plan->answer.begun = *place;
    if (rootplan_keep(plan, data)) return true;
    plan->answer.begun = before;
    return false;
}

static bool settle_unblamed(rootplan *plan, const ports_kfs_t *data, const rootplan_ended *how) {
    const rootplan_book book = rootplan_takes_back(plan);
    plan->answer.state = ROOTANSWER_TRYING;
    rootanswer_say(&plan->answer, how->sentence);
    plan->tries_it = false;
    plan->answer.begun = (rootanswer_place){.offset = 0};
    if (!rootplan_keep(plan, data)) return false;
    if (book == ROOTPLAN_IN_MARK && !rootplan_unmark(data)) plan->book = ROOTPLAN_IN_MARK;
    plan->after = plan->answer.number > 0 ? plan->answer.number - 1u : 0;
    return true;
}

static bool settle_ended(rootplan *plan, const ports_kfs_t *data, const rootplan_ended *how) {
    const bool waits = how != NULL && how->end == ROOTPLAN_AT_START;
    const rootplan_book book = waits ? rootplan_takes_back(plan) : ROOTPLAN_UNCOUNTED;
    if (how != NULL && how->end == ROOTPLAN_SWITCHED) plan->answer.place = plan->answer.begun;
    if (how != NULL) rootplan_ends(plan, how);
    plan->answer.begun = (rootanswer_place){.offset = 0};
    if (!rootplan_keep(plan, data)) return false;
    if (book == ROOTPLAN_IN_MARK && !rootplan_unmark(data)) plan->book = ROOTPLAN_IN_MARK;
    return true;
}

bool rootplan_settles(rootplan *plan, const ports_kfs_t *data, const rootplan_ended *how) {
    static rootplan before;
    bool settled;
    before = *plan;
    settled = how != NULL && how->end == ROOTPLAN_UNBLAMED ? settle_unblamed(plan, data, how) : settle_ended(plan, data, how);
    if (!settled) *plan = before;
    return settled;
}

static rootplan_wrote write_mark(const rootplan *plan, const ports_kfs_t *data) {
    const rootplan_mark mark = rootplan_next_mark(plan);
    ports_kfs_err_t result;
    core_buf_t line;
    if (!core_buf_init(&line, text, MARK_BYTES)) return ROOTPLAN_NO_MARK;
    core_buf_put_u64(&line, mark.number);
    core_buf_put_str(&line, core_str_from_cstr(" "));
    core_buf_put_u64(&line, mark.tries);
    core_buf_put_str(&line, core_str_from_cstr(" "));
    core_buf_put_u64(&line, mark.ends);
    core_buf_put_str(&line, core_str_from_cstr("\n"));
    result = write_whole(data, MARK_FILE, &line);
    if (result == PORTS_KFS_E_NO_SPACE) return ROOTPLAN_NO_ROOM;
    return result == PORTS_KFS_OK ? ROOTPLAN_MARKED : ROOTPLAN_NO_MARK;
}

bool rootplan_unmark(const ports_kfs_t *data) {
    const ports_kfs_err_t result = data->ops->remove(data->ctx, core_str_from_cstr(MARK_FILE));
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_NOT_FOUND;
}

static bool no_old_mark(const ports_kfs_t *data) {
    rootplan_mark old;
    return rootplan_unmark(data) || !mark_read(data, &old);
}

bool rootplan_counts(rootplan *plan, const ports_kfs_t *data) {
    bool counted;
    if (!plan->owes_mark) return true;
    if (!rootplan_keep(plan, data)) return false;
    rootplan_marked(plan, write_mark(plan, data));
    counted = plan->book != ROOTPLAN_IN_ANSWER || (no_old_mark(data) && rootplan_keep(plan, data));
    if (!counted) counted = rootplan_takes_back(plan) == ROOTPLAN_UNCOUNTED;
    counted = counted && plan->book != ROOTPLAN_UNCOUNTED;
    plan->owes_mark = !counted;
    return counted;
}

bool rootplan_stops(rootplan *plan, const ports_kfs_t *data) {
    const rootplan_book book = rootplan_takes_back(plan);
    if (book == ROOTPLAN_IN_ANSWER) return rootplan_keep(plan, data);
    return book == ROOTPLAN_UNCOUNTED || rootplan_unmark(data);
}

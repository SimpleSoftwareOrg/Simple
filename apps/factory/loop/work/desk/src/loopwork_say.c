#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/desk/loopdesk.h"
#include "lib/fmt/jw/jw.h"
#include "rt/require.h"

enum { LOOPWORK_SECOND = 1000, LOOPWORK_SAID = 200, LOOPWORK_BEAT_MS = 10000, LOOPWORK_NUMBER_BYTES = 32 };

void loopwork_note_trouble(loopwork *work, const char *step, core_str_t said) {
    core_buf_t into;
    CORE_BUF_START(&into, work->trouble);
    looptext_put(&into, step);
    if (said.len > 0) looptext_put(&into, ": ");
    core_buf_put_str(&into, looptext_cut(said, LOOPWORK_SAID));
}

bool loopwork_fail(loopwork *work, const char *step, core_str_t said) {
    loopwork_note_trouble(work, step, said);
    return false;
}

bool loopwork_held(loopwork *work) {
    work->held = true;
    return false;
}

void loopwork_put_issue(core_buf_t *into, int64_t issue) {
    core_buf_put_char(into, '#');
    core_buf_put_u64(into, (uint64_t)issue);
}

int64_t loopwork_now(const loopwork *work) {
    return work->world->ops->now_ms(work->world->context) / LOOPWORK_SECOND;
}

void loopwork_empty_arena(loopwork *work, loopwork_store store) {
    rigor_require(core_arena_reset_to(&work->arena[store], 0));
}

core_arena_t *loopwork_arena(loopwork *work, loopwork_store store) {
    loopwork_empty_arena(work, store);
    return &work->arena[store];
}

bool loopwork_file(loopwork *work, const ports_kfs_t *files, const char *name, core_str_t *text) {
    size_t length = 0;
    const ports_kfs_err_t error = files->ops->read_all(files->ctx, core_str_from_cstr(name), work->line, sizeof work->line, &length);
    *text = (core_str_t){NULL, 0};
    if (error == PORTS_KFS_E_NOT_FOUND) return true;
    if (error != PORTS_KFS_OK) return loopwork_fail(work, "cannot read", core_str_from_cstr(name));
    *text = (core_str_t){work->line, length};
    return true;
}

void loopwork_note_hold(loopwork *work) {
    const ports_kfs_t *home = &work->world->home;
    core_buf_t into;
    char text[LOOPWORK_SAID];
    size_t length = 0;
    const ports_kfs_err_t error = home->ops->read_all(home->ctx, core_str_from_cstr("STOP"), text, sizeof text, &length);
    CORE_BUF_START(&into, work->hold);
    if (error == PORTS_KFS_E_NOT_FOUND) return;
    if (error == PORTS_KFS_OK && looptext_whole((core_str_t){text, length})) core_buf_put_str(&into, core_str_trim((core_str_t){text, length}));
    if (core_buf_len(&into) == 0) looptext_put(&into, "stop");
}

bool loopwork_read_hold(loopwork *work) {
    loopwork_note_hold(work);
    return work->hold[0] != '\0';
}

bool loopwork_free(loopwork *work) {
    return loopwork_read_hold(work) || work->book.halt[0] != '\0' ? loopwork_held(work) : true;
}

bool loopwork_free_to_queue(loopwork *work) {
    const bool holds = loopwork_read_hold(work) && !looptext_begins(core_str_from_cstr(work->hold), looprules_only_starts);
    return holds || work->book.halt[0] != '\0' ? loopwork_held(work) : true;
}

static void loopwork_begin_event(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    work->event = (loopevent){.what = what};
    if (ticket != NULL) work->event.number[LOOPEVENT_ISSUE] = ticket->issue;
}

loopevent *loopwork_event(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    loopwork_begin_event(work, what, ticket);
    return &work->event;
}

static bool loopwork_print(loopwork *work) {
    core_buf_t into;
    CORE_BUF_START(&into, work->line);
    if (!work->world->ops->local(work->world->context, "%d %b %H:%M:%S ", &into)) return false;
    loopevent_print(&work->event, &into);
    core_buf_put_char(&into, '\n');
    return work->world->ops->say(work->world->context, core_buf_str(&into));
}

static bool loopwork_keep(loopwork *work) {
    const ports_kfs_t *home = &work->world->home;
    core_buf_t into;
    core_str_t line;
    core_buf_start(&into, work->line, LOOPEVENT_LINE_BYTES);
    work->event.when = loopwork_now(work);
    if (!loopevent_write(&work->event, &into)) return loopwork_fail(work, "the journal cannot say it", (core_str_t){NULL, 0});
    core_buf_put_char(&into, '\n');
    line = core_buf_str(&into);
    if (core_buf_overflow(&into)) return loopwork_fail(work, "the line for the journal is too long", (core_str_t){NULL, 0});
    if (home->ops->append_sync(home->ctx, core_str_from_cstr("journal.jsonl"), line.ptr, line.len) != PORTS_KFS_OK) {
        return loopwork_fail(work, "the journal cannot be written", (core_str_t){NULL, 0});
    }
    if (!loopbook_fold(&work->book, &work->event)) return loopwork_fail(work, "the book is full", (core_str_t){NULL, 0});
    (void)loopwork_print(work);
    return true;
}

bool loopwork_tell(loopwork *work) {
    const loopevent_what what = work->event.what;
    if (!loopwork_keep(work)) return false;
    if (what != LOOPEVENT_ENDED && what != LOOPEVENT_ASIDE && what != LOOPEVENT_NO && what != LOOPEVENT_RED) return true;
    if (!loopbook_too_many_bad(&work->book) || work->book.halt[0] != '\0') return true;
    loopwork_event(work, LOOPEVENT_HALT, NULL)->text[LOOPEVENT_WHY] = core_str_from_cstr("four of the last six pieces failed");
    return loopwork_keep(work);
}

bool loopwork_tell_plain(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    loopwork_begin_event(work, what, ticket);
    return loopwork_tell(work);
}

bool loopwork_aside(loopwork *work, const loopbook_ticket *ticket, core_str_t why, bool bad) {
    loopevent *event = loopwork_event(work, LOOPEVENT_ASIDE, ticket);
    event->text[LOOPEVENT_WHY] = why;
    if (bad) event->flag[LOOPEVENT_BAD] = LOOPEVENT_TRUE;
    return loopwork_tell(work);
}

void loopwork_begin_words(loopwork *work, const char *words) {
    CORE_BUF_START(&work->words, work->words_text);
    looptext_put(&work->words, words);
}

void loopwork_begin_plain(loopwork *work, const char *word) {
    CORE_BUF_START(&work->asks, work->asks_text);
    (void)work->world->ops->local(work->world->context, "%d %b %H:%M ", &work->asks);
    looptext_put(&work->asks, word);
}

void loopwork_begin_ask(loopwork *work, const char *word, const loopbook_ticket *ticket) {
    loopwork_begin_plain(work, word);
    looptext_put(&work->asks, " #");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->issue);
}

bool loopwork_ask(loopwork *work) {
    const ports_kfs_t *home = &work->world->home;
    core_str_t line;
    core_buf_put_char(&work->asks, '\n');
    line = core_buf_str(&work->asks);
    if (home->ops->append_sync(home->ctx, core_str_from_cstr("asks.log"), line.ptr, line.len) == PORTS_KFS_OK) return true;
    return loopwork_fail(work, "cannot write", core_str_from_cstr("asks.log"));
}

static void loopwork_write_works(loopwork *work, json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("works"));
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        char text[LOOPWORK_NUMBER_BYTES];
        core_buf_t number;
        if (work->book.ticket[index].state != LOOPBOOK_WORKS) continue;
        CORE_BUF_START(&number, text);
        core_buf_put_u64(&number, (uint64_t)work->book.ticket[index].issue);
        json_w_string(writer, core_buf_str(&number));
    }
    json_w_end_array(writer);
}

static bool loopwork_write_alive(loopwork *work, const char *state, core_str_t why, core_buf_t *into) {
    json_writer_t writer;
    json_w_start(&writer, into);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("at"));
    json_w_i64(&writer, loopwork_now(work));
    json_w_key(&writer, core_str_from_cstr("pid"));
    json_w_i64(&writer, work->world->process);
    json_w_key(&writer, core_str_from_cstr("state"));
    json_w_string(&writer, core_str_from_cstr(state));
    json_w_key(&writer, core_str_from_cstr("why"));
    json_w_string(&writer, looptext_whole(why) ? why : core_str_from_cstr("the reason is not readable text"));
    loopwork_write_works(work, &writer);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

bool loopwork_alive(loopwork *work, const char *state, core_str_t why) {
    const loopworld *world = work->world;
    core_buf_t into;
    core_buf_t path;
    CORE_BUF_START(&into, work->line);
    CORE_BUF_START(&path, work->asks_text);
    if (!loopwork_write_alive(work, state, why, &into)) return false;
    core_buf_put_char(&into, '\n');
    core_buf_put_str(&path, world->home_path);
    looptext_put(&path, "/alive.json.new");
    return world->ops->lay(world->context, core_buf_str(&path), core_buf_str(&into)) && world->ops->move(world->context, "alive.json.new", "alive.json");
}

void loopwork_beat(loopwork *work, core_str_t why) {
    const int64_t now = work->world->ops->now_ms(work->world->context);
    if (now - work->beaten_ms <= LOOPWORK_BEAT_MS) return;
    work->beaten_ms = now;
    (void)loopwork_alive(work, loopwork_read_hold(work) ? "hold" : "on", why);
}

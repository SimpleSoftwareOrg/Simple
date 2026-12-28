#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

static bool loopwork_print_line(const loopwork *work, core_buf_t *into) {
    core_buf_put_char(into, '\n');
    return work->world->ops->say(work->world->context, core_buf_str(into));
}

static core_buf_t *loopwork_begin_line(loopwork *work, const char *words) {
    (void)core_buf_init(&work->words, work->patch, sizeof work->patch);
    looptext_put(&work->words, words);
    return &work->words;
}

static bool loopwork_say_alive(loopwork *work) {
    core_buf_t *into = loopwork_begin_line(work, "alive: ");
    core_str_t text;
    if (!loopwork_file(work, &work->world->home, "alive.json", &text)) return false;
    core_buf_put_str(into, text.ptr == NULL ? core_str_from_cstr("never") : core_str_trim(text));
    return loopwork_print_line(work, into);
}

static bool loopwork_say_stop(loopwork *work) {
    core_buf_t *into = loopwork_begin_line(work, "stop: ");
    looptext_put(into, loopwork_read_hold(work) ? work->hold : "no");
    looptext_put(into, " | stopped by itself: ");
    looptext_put(into, work->book.halt[0] != '\0' ? work->book.halt : "no");
    looptext_put(into, " | last pieces: ");
    for (uint32_t index = 0; index < work->book.results; index++) core_buf_put_char(into, work->book.bad[index] ? 'x' : '.');
    looptext_put(into, " | runs in all: ");
    core_buf_put_u64(into, work->book.starts);
    return loopwork_print_line(work, into);
}

static core_str_t loopwork_why_of(const loopwork *work, int64_t issue) {
    for (uint32_t index = 0; index < work->order.count; index++) {
        if (work->order.ticket[index].issue == issue) return work->order.ticket[index].why;
    }
    return core_str_from_cstr("not on the list");
}

static bool loopwork_say_next(loopwork *work) {
    work->state = (looppick_view){.conf = &work->conf, .order = &work->order};
    looppick_next(&work->state, &work->book, &work->next);
    for (uint32_t index = 0; index < work->next.count; index++) {
        const int64_t issue = work->next.issue[index];
        const loopbook_word *word = loopbook_word_of(&work->book, issue);
        core_buf_t *into = loopwork_begin_line(work, "waits #");
        core_buf_put_u64(into, (uint64_t)issue);
        looptext_put(into, word != NULL && word->first ? " (FIRST, a person said so) " : " ");
        core_buf_put_str(into, loopwork_why_of(work, issue));
        if (!loopwork_print_line(work, into)) return false;
    }
    return true;
}

static bool loopwork_say_later(loopwork *work) {
    core_buf_t *into = loopwork_begin_line(work, "not now, a person said so:");
    bool none = true;
    for (uint32_t index = 0; index < work->book.words; index++) {
        if (work->book.word[index].first) continue;
        looptext_put(into, " #");
        core_buf_put_u64(into, (uint64_t)work->book.word[index].issue);
        none = false;
    }
    if (none) looptext_put(into, " none");
    return loopwork_print_line(work, into);
}

static const char *loopwork_waits_for(const loopbook_ticket *ticket) {
    if (ticket->state == LOOPBOOK_READING) return " waits for a reader";
    if (!loopbook_is_open(ticket)) return "";
    return ticket->kept ? " has its yes and waits for its checks" : " is read beside its checks";
}

static bool loopwork_say_ticket(loopwork *work, const loopbook_ticket *ticket) {
    core_buf_t *into = loopwork_begin_line(work, "#");
    core_buf_put_u64(into, (uint64_t)ticket->issue);
    core_buf_put_char(into, ' ');
    looptext_put(into, loopbook_state_name(ticket->state));
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)ticket->run);
    looptext_put(into, " try ");
    core_buf_put_u64(into, ticket->tries);
    looptext_put(into, loopwork_waits_for(ticket));
    if (ticket->pull > 0) {
        looptext_put(into, " pull=");
        core_buf_put_u64(into, (uint64_t)ticket->pull);
    }
    if (ticket->why[0] != '\0') {
        looptext_put(into, " why=");
        looptext_put(into, ticket->why);
    }
    return loopwork_print_line(work, into);
}

bool loopwork_status(loopwork *work) {
    core_str_t text;
    if (!loopwork_file(work, &work->world->home, "tickets.json", &text)) return false;
    if (!loopconf_read_order(loopwork_arena(work, LOOPWORK_ORDER), text, &work->order)) {
        return loopwork_fail(work, "cannot be read", core_str_from_cstr("tickets.json"));
    }
    if (!loopwork_say_alive(work) || !loopwork_say_stop(work) || !loopwork_say_next(work) || !loopwork_say_later(work)) return false;
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        if (!loopwork_say_ticket(work, &work->book.ticket[index])) return false;
    }
    return true;
}

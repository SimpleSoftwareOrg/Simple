#include "apps/factory/loop/loopcli.h"

#include <string.h>

#include "apps/factory/loop/read/looprules.h"
#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopcli_verdict.h"
#include "apps/factory/loop/work/status/loopstatus.h"

enum { LOOPCLI_MODE = 0644, LOOPCLI_SECOND = 1000, LOOPCLI_NOTHING = 0, LOOPCLI_STOP_WORDS = 150 };

typedef loopcli_end (*loopcli_action)(const loopcli *cli, const char *what, const loopcli_words *more);

typedef struct loopcli_row {
    const char *name;
    loopcli_action action;
} loopcli_row;

static const char loopcli_text[] =
    "factory-loop HOME run             work until ended, one at a time\n"
    "factory-loop HOME once            one round\n"
    "factory-loop HOME status          what it does now, each ticket and its state\n"
    "factory-loop HOME stop [WORDS]    nothing new is started, published or queued; `stop --runs` ends its runs at work too\n"
    "factory-loop HOME stop --starts [WORDS]   nothing new is asked of the factory; pull requests that are open go on\n"
    "factory-loop HOME go              takes the stop away, also one the loop gave itself\n"
    "factory-loop HOME verdict RUN DIGEST yes|no --reader|--person NAME [--closes] [NOTEFILE]\n"
    "factory-loop HOME retry ISSUE     a ticket that was set aside is new again\n"
    "factory-loop HOME first|later|free ISSUE   before all others, not now, or no word any more\n"
    "factory-loop HOME hold ISSUE      nothing is done with this ticket, whatever its state, until `free ISSUE`\n";

loopcli_end loopcli_usage(const loopworld *world) {
    return world->ops->say(world->context, core_str_from_cstr(loopcli_text)) ? LOOPCLI_USAGE : LOOPCLI_WRONG;
}

static void loopcli_tell(const loopcli *cli, const char *words) {
    (void)cli->world->ops->say(cli->world->context, core_str_from_cstr(words));
    (void)cli->world->ops->say(cli->world->context, core_str_from_cstr("\n"));
}

loopcli_end loopcli_trouble(const loopcli *cli, const char *words) {
    loopcli_tell(cli, words);
    return LOOPCLI_WRONG;
}

static bool loopcli_says(const loopcli_words *more, const char *option) {
    return more->count > 0 && strcmp(more->word[0], option) == 0;
}

static core_str_t loopcli_join(const loopcli_words *more, uint32_t first, core_buf_t *into) {
    for (uint32_t index = first; index < more->count; index++) {
        if (index > first) core_buf_put_char(into, ' ');
        looptext_put(into, more->word[index]);
    }
    return looptext_cut(core_str_trim(core_buf_str(into)), LOOPCLI_STOP_WORDS);
}

static core_str_t loopcli_stop_text(const loopcli *cli, const loopcli_words *more) {
    const bool starts = loopcli_says(more, "--starts");
    core_buf_t into;
    core_str_t words;
    if (loopcli_says(more, "--runs")) return core_str_from_cstr(looprules_ends_runs);
    CORE_BUF_START(&into, cli->work->why);
    words = loopcli_join(more, starts ? 1 : 0, &into);
    CORE_BUF_START(&into, cli->work->hold);
    if (starts) {
        looptext_put(&into, looprules_only_starts);
    } else if (words.len == 0 || looptext_begins(words, looprules_only_starts) || looptext_is(words, looprules_ends_runs)) {
        looptext_put(&into, "stop");
    }
    if (core_buf_len(&into) > 0 && words.len > 0) looptext_put(&into, starts ? " " : ": ");
    core_buf_put_str(&into, words);
    return core_buf_str(&into);
}

static loopcli_end loopcli_stop(const loopcli *cli, const char *what, const loopcli_words *more) {
    const ports_kfs_t *home = &cli->world->home;
    const core_str_t text = loopcli_stop_text(cli, more);
    (void)what;
    if (home->ops->replace(home->ctx, core_str_from_cstr("STOP"), (ports_bytes_t){text.ptr, text.len}, LOOPCLI_MODE) == PORTS_KFS_OK) return LOOPCLI_DONE;
    return loopcli_trouble(cli, "the stop cannot be written");
}

static loopcli_end loopcli_order(const loopcli *cli, const char *before, const char *number, const char *after) {
    const ports_kfs_t *home = &cli->world->home;
    core_buf_t into;
    core_str_t line;
    CORE_BUF_START(&into, cli->work->why);
    looptext_put(&into, before);
    looptext_put(&into, number);
    looptext_put(&into, after);
    line = core_buf_str(&into);
    if (home->ops->append_sync(home->ctx, core_str_from_cstr("orders"), line.ptr, line.len) == PORTS_KFS_OK) return LOOPCLI_DONE;
    return loopcli_trouble(cli, "the order cannot be written");
}

static bool loopcli_read_number(const char *word, uint64_t *number) {
    core_str_t text = core_str_from_cstr(word);
    return looptext_take_number(&text, number) && text.len == 0;
}

static bool loopcli_is_number(const loopcli_words *more) {
    uint64_t number = 0;
    return more->count > 0 && more->word[0][0] != '0' && loopcli_read_number(more->word[0], &number);
}

static loopcli_end loopcli_go(const loopcli *cli, const char *what, const loopcli_words *more) {
    const ports_kfs_t *home = &cli->world->home;
    const ports_kfs_err_t error = home->ops->remove(home->ctx, core_str_from_cstr("STOP"));
    (void)what;
    (void)more;
    if (error != PORTS_KFS_OK && error != PORTS_KFS_E_NOT_FOUND) return loopcli_trouble(cli, "the stop cannot be taken away");
    return loopcli_order(cli, "{\"what\":\"go\"}\n", "", "");
}

static loopcli_end loopcli_retry(const loopcli *cli, const char *what, const loopcli_words *more) {
    (void)what;
    if (!loopcli_is_number(more)) return LOOPCLI_USAGE;
    return loopcli_order(cli, "{\"what\":\"retry\",\"issue\":", more->word[0], "}\n");
}

static loopcli_end loopcli_word(const loopcli *cli, const char *what, const loopcli_words *more) {
    if (!loopcli_is_number(more)) return LOOPCLI_USAGE;
    if (strcmp(what, "first") == 0) return loopcli_order(cli, "{\"what\":\"word\",\"for\":", more->word[0], ",\"word\":\"first\"}\n");
    if (strcmp(what, "later") == 0) return loopcli_order(cli, "{\"what\":\"word\",\"for\":", more->word[0], ",\"word\":\"later\"}\n");
    return loopcli_order(cli, "{\"what\":\"word\",\"for\":", more->word[0], ",\"word\":\"free\"}\n");
}

static bool loopcli_has_begun(loopbook_state state) {
    return state == LOOPBOOK_PRESSED || state == LOOPBOOK_PULL || state == LOOPBOOK_QUEUED || state == LOOPBOOK_DONE;
}

static loopcli_end loopcli_tell_no(const loopcli *cli, const char *number) {
    const char *words = "too late, this run does not wait for an answer any more";
    uint64_t run = 0;
    if (!loopcli_read_number(number, &run)) return LOOPCLI_USAGE;
    if (!loopwork_read_journal(cli->work, false)) return loopcli_trouble(cli, "the no is written, but the journal cannot be read");
    for (uint32_t index = 0; index < cli->work->book.tickets; index++) {
        const loopbook_ticket *ticket = &cli->work->book.ticket[index];
        if (ticket->run != (int64_t)run) continue;
        if (ticket->state == LOOPBOOK_READING || ticket->state == LOOPBOOK_YES || loopbook_is_open(ticket)) return LOOPCLI_DONE;
        if (loopcli_has_begun(ticket->state)) words = "too late, publishing has begun";
    }
    loopcli_tell(cli, words);
    return LOOPCLI_LATE;
}

static loopcli_end loopcli_verdict(const loopcli *cli, const char *what, const loopcli_words *more) {
    const char *trouble = NULL;
    (void)what;
    if (!loopcli_say_verdict(cli, more, &trouble)) return trouble == NULL ? LOOPCLI_USAGE : loopcli_trouble(cli, trouble);
    if (strcmp(more->word[LOOPCLI_VERDICT_WORD], "no") == 0) return loopcli_tell_no(cli, more->word[0]);
    return LOOPCLI_DONE;
}

static bool loopcli_load(const loopcli *cli, bool repair) {
    if (loopwork_open(cli->work, cli->world) && loopwork_read_settings(cli->work) && loopwork_read_journal(cli->work, repair)) return true;
    loopcli_tell(cli, cli->work->trouble);
    return false;
}

static loopcli_end loopcli_hold(const loopcli *cli, const char *what, const loopcli_words *more) {
    uint64_t issue = 0;
    bool known = false;
    (void)what;
    if (!loopcli_is_number(more) || !loopcli_read_number(more->word[0], &issue)) return LOOPCLI_USAGE;
    if (!loopcli_load(cli, false)) return LOOPCLI_WRONG;
    if (!loopwork_knows(cli->work, (int64_t)issue, &known)) return loopcli_trouble(cli, cli->work->trouble);
    if (!known) return loopcli_trouble(cli, "no such ticket: it is not on the list and has no line in the journal, so nothing is held");
    return loopcli_order(cli, "{\"what\":\"word\",\"for\":", more->word[0], ",\"word\":\"hold\"}\n");
}

static loopcli_end loopcli_status(const loopcli *cli, const char *what, const loopcli_words *more) {
    (void)what;
    (void)more;
    if (!loopcli_load(cli, false)) return LOOPCLI_WRONG;
    return loopwork_status(cli->work) ? LOOPCLI_DONE : loopcli_trouble(cli, cli->work->trouble);
}

static bool loopcli_pause(const loopcli *cli) {
    bool goes = cli->world->ops->rest(cli->world->context, LOOPCLI_NOTHING);
    for (int64_t second = 0; goes && second < cli->work->conf.number[LOOPCONF_PAUSE]; second++) {
        goes = cli->world->ops->rest(cli->world->context, LOOPCLI_SECOND);
    }
    return goes;
}

static void loopcli_end_clearing(const loopcli *cli) {
    bool goes = true;
    while (goes && cli->work->clean.clearing != 0) goes = cli->world->ops->rest(cli->world->context, LOOPCLI_SECOND) && loopwork_clean(cli->work);
}

static loopcli_end loopcli_work(const loopcli *cli, const char *what, const loopcli_words *more) {
    const bool once = strcmp(what, "once") == 0;
    (void)more;
    if (!cli->lock(cli->context)) {
        loopcli_tell(cli, "another loop holds the lock");
        return LOOPCLI_LOCKED;
    }
    if (!loopcli_load(cli, true)) return LOOPCLI_WRONG;
    loopwork_round(cli->work);
    if (once) loopcli_end_clearing(cli);
    while (!once && loopcli_pause(cli)) {
        if (!loopwork_read_settings(cli->work)) return loopcli_trouble(cli, cli->work->trouble);
        loopwork_round(cli->work);
    }
    return LOOPCLI_DONE;
}

static const loopcli_row loopcli_rows[] = {
    {"run", loopcli_work},   {"once", loopcli_work},   {"status", loopcli_status}, {"stop", loopcli_stop},    {"go", loopcli_go},
    {"retry", loopcli_retry}, {"first", loopcli_word}, {"later", loopcli_word},     {"free", loopcli_word},    {"verdict", loopcli_verdict},
    {"hold", loopcli_hold},
};

loopcli_end loopcli_run(const loopcli *cli, const char *what, const loopcli_words *more) {
    for (size_t index = 0; index < sizeof loopcli_rows / sizeof loopcli_rows[0]; index++) {
        if (strcmp(what, loopcli_rows[index].name) == 0) {
            const loopcli_end end = loopcli_rows[index].action(cli, what, more);
            return end == LOOPCLI_USAGE ? loopcli_usage(cli->world) : end;
        }
    }
    return loopcli_usage(cli->world);
}

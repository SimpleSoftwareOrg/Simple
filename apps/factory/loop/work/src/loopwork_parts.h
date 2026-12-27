#ifndef APPS_FACTORY_LOOP_WORK_SRC_LOOPWORK_PARTS_H
#define APPS_FACTORY_LOOP_WORK_SRC_LOOPWORK_PARTS_H

#include "apps/factory/loop/work/loopwork.h"

typedef struct loopwork_wish {
    int64_t run;
    int64_t issue;
    int64_t minutes;
    int64_t project;
    core_str_t note;
} loopwork_wish;

int64_t loopwork_since_end(loopwork *work, const loopbook_ticket *ticket);
void loopwork_wait_on(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_fail(loopwork *work, const char *step, core_str_t said);
bool loopwork_held(loopwork *work);
bool loopwork_free(loopwork *work);
bool loopwork_free_to_queue(loopwork *work);
bool loopwork_read_hold(loopwork *work);
int64_t loopwork_now(const loopwork *work);
core_arena_t *loopwork_arena(loopwork *work, loopwork_store store);
bool loopwork_file(loopwork *work, const ports_kfs_t *files, const char *name, core_str_t *text);

loopevent *loopwork_event(loopwork *work, loopevent_what what, const loopbook_ticket *ticket);
bool loopwork_tell(loopwork *work);
bool loopwork_tell_plain(loopwork *work, loopevent_what what, const loopbook_ticket *ticket);
bool loopwork_aside(loopwork *work, const loopbook_ticket *ticket, core_str_t why, bool bad);
void loopwork_begin_words(loopwork *work, const char *words);
void loopwork_begin_plain(loopwork *work, const char *word);
void loopwork_begin_ask(loopwork *work, const char *word, const loopbook_ticket *ticket);
bool loopwork_ask(loopwork *work);
bool loopwork_alive(loopwork *work, const char *state, core_str_t why);

bool loopwork_factory(loopwork *work, const char *action, const loopwork_wish *wish);
bool loopwork_look_at(loopwork *work, int64_t run);
looprules_kind loopwork_ending(const loopwork *work);
bool loopwork_find_patch(loopwork *work);
uint64_t loopwork_started(const loopwork *work);

void loopwork_github(loopwork *work, const char *words);
bool loopwork_call(loopwork *work);
bool loopwork_read_issue(loopwork *work, int64_t issue);
bool loopwork_read_pulls(loopwork *work);
bool loopwork_read_pull(loopwork *work, int64_t pull);
bool loopwork_mark(loopwork *work, loopbook_ticket *ticket, bool marked);
bool loopwork_may_land(loopwork *work);

bool loopwork_open_reading(loopwork *work, int64_t run, ports_kfs_t *files);
bool loopwork_read_verdicts(loopwork *work, const loopbook_ticket *ticket, const ports_kfs_t *files);
void loopwork_read_neighbours(loopwork *work);
bool loopwork_ask_reading(loopwork *work, loopbook_ticket *ticket);
bool loopwork_at_reading(loopwork *work, loopbook_ticket *ticket);
bool loopwork_late_no(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_at_no(loopwork *work, loopbook_ticket *ticket);
bool loopwork_at_yes(loopwork *work, loopbook_ticket *ticket);
bool loopwork_at_pressed(loopwork *work, loopbook_ticket *ticket);
bool loopwork_at_published(loopwork *work, loopbook_ticket *ticket);
bool loopwork_end_by_person(loopwork *work, loopbook_ticket *ticket);
bool loopwork_at_pull(loopwork *work, loopbook_ticket *ticket);
void loopwork_put_issue(core_buf_t *into, int64_t issue);
loopwork_wait *loopwork_waiting(loopwork *work, int64_t issue);
void loopwork_set_wait(loopwork *work, int64_t issue, int64_t seconds, core_str_t why);
bool loopwork_begin(loopwork *work, int64_t issue);
bool loopwork_start(loopwork *work);
bool loopwork_clean(loopwork *work);
bool loopwork_drop_run(loopwork *work);
void loopwork_beat(loopwork *work, core_str_t why);
bool loopwork_check(loopwork *work, loopbook_ticket *ticket);
bool loopwork_drop_checks(loopwork *work);

#endif

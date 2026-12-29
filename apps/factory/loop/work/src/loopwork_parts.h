#ifndef APPS_FACTORY_LOOP_WORK_SRC_LOOPWORK_PARTS_H
#define APPS_FACTORY_LOOP_WORK_SRC_LOOPWORK_PARTS_H

#include "apps/factory/loop/work/loopwork.h"

bool loopwork_aside_run(loopwork *work, const loopbook_ticket *ticket, core_str_t why, bool bad);
bool loopwork_too_often(loopwork *work, const loopbook_ticket *ticket);
void loopwork_answered(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_no_issue(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_steps_note(loopwork *work, const loopbook_ticket *ticket, core_buf_t *note);
int64_t loopwork_since_end(loopwork *work, const loopbook_ticket *ticket);
void loopwork_wait_on(loopwork *work, const loopbook_ticket *ticket);

bool loopwork_open_reading(loopwork *work, int64_t run, ports_kfs_t *files);
bool loopwork_put_file(loopwork *work, const ports_kfs_t *files, const char *name, core_str_t bytes);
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
bool loopwork_at_held(loopwork *work, loopbook_ticket *ticket);
void loopwork_begin_pull(loopwork *work, const char *word, const loopbook_ticket *ticket);
bool loopwork_ask_pull(loopwork *work, const char *word, const char *words, const loopbook_ticket *ticket);
void loopwork_put_names(const loopwork *work, core_buf_t *into, const char *between);
bool loopwork_red(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_no_more(loopwork *work, const loopbook_ticket *ticket, core_str_t why);
bool loopwork_from_red(loopwork *work, const loopbook_ticket *ticket, bool *goes_on);
bool loopwork_merged_while_held(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_leave_pull(loopwork *work, const loopbook_ticket *ticket);
loopwork_wait *loopwork_waiting(loopwork *work, int64_t issue);
void loopwork_set_wait(loopwork *work, int64_t issue, int64_t seconds, core_str_t why);
bool loopwork_is_full(loopwork *work);
bool loopwork_begin(loopwork *work, int64_t issue);
bool loopwork_start(loopwork *work);
void loopwork_leave_clearing(loopwork *work, int64_t run);
bool loopwork_drop_run(loopwork *work);
bool loopwork_check(loopwork *work, loopbook_ticket *ticket);
bool loopwork_ask_beside(loopwork *work, loopbook_ticket *ticket);
bool loopwork_hear_beside(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_is_asked(const loopwork *work, const loopbook_ticket *ticket);
bool loopwork_checks_first(const loopwork *work, const loopbook_ticket *ticket);
bool loopwork_beside(loopwork *work, loopbook_ticket *ticket);
bool loopwork_withdraw(loopwork *work, const loopbook_ticket *ticket);
bool loopwork_drop_checks(loopwork *work);

#endif

#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_SRC_RUN_LEDGER_APPLY_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_SRC_RUN_LEDGER_APPLY_H

#include "systems/factory_work/run/run_ledger/src/run_ledger_glue.h"

void run_ledger_apply_answered(run_ledger_book *book, const ev_head *head, const run_answered *event);
void run_ledger_apply_follows(run_ledger_book *book, const ev_head *head, const run_follows *event);
void run_ledger_apply_limit(run_ledger_book *book, const ev_head *head, const run_limit *event);
void run_ledger_apply_limits_set(run_ledger_book *book, const ev_head *head, const run_limits_set *event);
void run_ledger_apply_limits_reached(run_ledger_book *book, const ev_head *head, const run_limits_reached *event);
void run_ledger_apply_place_set(run_ledger_book *book, const ev_head *head, const run_place_set *event);
void run_ledger_apply_project_set(run_ledger_book *book, const ev_head *head, const run_project_set *event);
void run_ledger_apply_brief_wanted(run_ledger_book *book, const ev_head *head, const run_brief_wanted *event);
void run_ledger_apply_brief_titled(run_ledger_book *book, const ev_head *head, const run_brief_titled *event, ev_bytes title);
void run_ledger_apply_clone_based(run_ledger_book *book, const ev_head *head, const run_clone_based *event);
void run_ledger_apply_proc_started(run_ledger_book *book, const ev_head *head, const proc_started *event);
void run_ledger_apply_brief_failed(run_ledger_book *book, const ev_head *head, const run_brief_failed *event);
void run_ledger_apply_clone_failed(run_ledger_book *book, const ev_head *head, const run_clone_failed *event);
void run_ledger_apply_refused(run_ledger_book *book, const ev_head *head, const run_refused *event);
void run_ledger_apply_agent_usage(run_ledger_book *book, const ev_head *head, const run_agent_usage *event);
void run_ledger_apply_agent_ended(run_ledger_book *book, const ev_head *head, const run_agent_ended *event);
void run_ledger_apply_patch_ready(run_ledger_book *book, const ev_head *head, const run_patch_ready *event);
void run_ledger_apply_report_read(run_ledger_book *book, const ev_head *head, const run_report_read *event);
void run_ledger_apply_patch_failed(run_ledger_book *book, const ev_head *head, const run_patch_failed *event);
void run_ledger_apply_blob_close(run_ledger_book *book, const ev_head *head, const io_blob_close *event);
void run_ledger_apply_said(run_ledger_book *book, const ev_head *head, const run_said_ready *event);
void run_ledger_apply_publish_wanted(run_ledger_book *book, const ev_head *head, const run_publish_wanted *event);
void run_ledger_apply_published(run_ledger_book *book, const ev_head *head, const run_published *event);
void run_ledger_apply_publish_failed(run_ledger_book *book, const ev_head *head, const run_publish_failed *event);
void run_ledger_apply_pull_seen(run_ledger_book *book, const ev_head *head, const run_pull_seen *event);
void run_ledger_apply_pull_merge(run_ledger_book *book, const ev_head *head, const run_pull_merge *event);
void run_ledger_apply_discard_wanted(run_ledger_book *book, const ev_head *head, const run_discard_wanted *event);
void run_ledger_apply_discarded(run_ledger_book *book, const ev_head *head, const run_discarded *event);

#endif

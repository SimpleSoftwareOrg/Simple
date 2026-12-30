#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_SRC_NOTIFY_VIEW_GLUE_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_SRC_NOTIFY_VIEW_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/front/shared/watchbook/watchbook.h"

typedef struct notify_view_subject {
    const notify_answered *answered;
    const alerts_list *list;
    const front_people_people *people;
    const watchbook_state *book;
    core_str_t text;
} notify_view_subject;

typedef struct notify_view_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} notify_view_plan;

__attribute__((warn_unused_result)) unsigned char *notify_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const alerts_list *notify_view_read_list(const ev_view *view);
__attribute__((warn_unused_result)) const front_people_people *notify_view_read_people(const ev_view *view);
__attribute__((warn_unused_result)) const watchbook_state *notify_view_read_book(const ev_view *view);

void notify_view_on_answered(const ev_view *view, const ev_head *head, const notify_answered *event, ev_out *out);
__attribute__((warn_unused_result)) notify_view_plan notify_view_plan_for(const notify_view_subject *subject, uint32_t tail_bytes);
__attribute__((warn_unused_result)) notify_view_plan notify_view_plan_broken(void);
__attribute__((warn_unused_result)) alerts_filter notify_view_filter(const notify_answered *answered);
__attribute__((warn_unused_result)) bool notify_view_filter_valid(const notify_answered *answered);

void notify_view_put_time(rows *builder, int64_t utc);
void notify_view_put_person(rows *builder, const front_people_people *people, uint32_t person);
void notify_view_put_subject(rows *builder, const alerts_record *record);
void notify_view_put_line(rows *builder, const notify_view_subject *subject, uint32_t notification);
void notify_view_put_alarms(rows *builder, const notify_view_subject *subject);
void notify_view_put_open_left(rows *builder, const alerts_list *list);

void notify_view_fill_list(rows *builder, const void *subject);
void notify_view_fill_done(rows *builder, const void *subject);
void notify_view_fill_unchanged(rows *builder, const void *subject);
void notify_view_fill_refused(rows *builder, const void *subject);
void notify_view_fill_bad_arguments(rows *builder, const void *subject);
void notify_view_fill_broken(rows *builder, const void *subject);

#endif

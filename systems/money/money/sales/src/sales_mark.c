#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/src/sales_glue.h"
#include "systems/money/money/sales/src/sales_night.h"

typedef struct sales_marks {
    const money_sales_shared_sales *part;
    int64_t before;
    int64_t after;
} sales_marks;

static bool mark_adds_nothing(int64_t stored, int64_t up_to_utc) {
    if (up_to_utc <= stored) return true;
    return stored > up_to_utc - SALES_TAKEN_STEP_S &&
           eutime_night(up_to_utc, MONEY_SALES_SHARED_UTC_OFFSET_S) ==
               eutime_night(stored, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static void reject_mark(ev_out *out) {
    money_sales_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = MONEY_SALES_COMMAND_TAKEN_UP_TO;
    rejected.reason = SALES_REJECT_BAD_TIME;
    if (sales_emit_rejected(out, &rejected, 0) != NULL) ev_commit(out);
}

static uint32_t nights_used(const money_sales_shared_sales *part) {
    return part->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? part->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
}

static bool turns_final(const sales_marks *marks, int32_t night, sales_change *change) {
    if (!sales_change_open(change, marks->part, night, marks->before)) return false;
    sales_change_mark(change, marks->after);
    return sales_change_differs(change);
}

typedef struct sales_walk {
    ev_out *out;
    uint32_t skip;
    uint32_t turned;
} sales_walk;

static void walk_nights(const sales_marks *marks, sales_walk *walk) {
    uint32_t used = nights_used(marks->part);
    int32_t last = INT32_MIN;
    sales_change change;
    for (uint32_t position = 0; position < used; position++) {
        int32_t night = marks->part->nights[position].night;
        if (position > 0 && night <= last) continue;
        last = night;
        if (!turns_final(marks, night, &change)) continue;
        if (walk->out != NULL && walk->turned >= walk->skip) sales_change_publish(&change, walk->out);
        walk->turned++;
    }
}

static void publish_final_nights(const sales_marks *marks, ev_out *out) {
    sales_walk counted = {.out = NULL};
    sales_walk published = {.out = out};
    walk_nights(marks, &counted);
    if (counted.turned > SALES_FIGURES_PER_MARK) published.skip = counted.turned - SALES_FIGURES_PER_MARK;
    walk_nights(marks, &published);
}

void sales_on_put_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out) {
    const money_sales_shared_sales *part = sales_read_sales_shared(view);
    sales_marks marks = {.part = part, .after = event->up_to_utc};
    (void)head;
    if (part == NULL) return;
    if (!sales_mark_valid(event->up_to_utc)) {
        reject_mark(out);
        return;
    }
    marks.before = money_sales_shared_taken_up_to(part);
    if (mark_adds_nothing(marks.before, marks.after) || !sales_emit_taken_up_to(out, event)) return;
    publish_final_nights(&marks, out);
}

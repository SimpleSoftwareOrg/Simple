#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/moveover/moveover.h"

typedef struct moveover_list {
    core_buf_t *into;
    const char *before;
} moveover_list;

static const char *const names[] = {"no such part", "runs and reviews", "tickets", "landing order", "home of the code"};

static void add(moveover_list *list, const char *text) {
    core_buf_put_str(list->into, core_str_from_cstr(list->before));
    core_buf_put_str(list->into, core_str_from_cstr(text));
    list->before = ", ";
}

static void put_share(core_buf_t *into, uint64_t has, uint64_t wanted) {
    core_buf_put_u64(into, has);
    core_buf_put_str(into, core_str_from_cstr(" of "));
    core_buf_put_u64(into, wanted);
}

static void put_missing(moveover_list *list, const moveover_view *view) {
    if (view->quiet_days < view->quiet_days_wanted) {
        add(list, "day ");
        put_share(list->into, view->quiet_days, view->quiet_days_wanted);
    }
    if (view->compared < view->compared_wanted) {
        add(list, "");
        put_share(list->into, view->compared, view->compared_wanted);
    }
    if (view->waits_for != MOVEOVER_NO_PART) {
        add(list, "waits for ");
        core_buf_put_str(list->into, core_str_from_cstr(names[view->waits_for]));
    }
}

void moveover_put(core_buf_t *into, const moveover_view *view) {
    moveover_list list = {.into = into, .before = ": "};
    core_buf_put_str(into, core_str_from_cstr(names[view->part]));
    if (view->moved) {
        add(&list, "moved");
    } else if (view->may_move) {
        add(&list, "may move");
    } else {
        put_missing(&list, view);
    }
}

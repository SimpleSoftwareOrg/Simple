#ifndef APPS_DESK_PAGES_DESK_PAGES_H
#define APPS_DESK_PAGES_DESK_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/pageread/pageread.h"
#include "lib/fmt/deskplan/deskplan.h"
#include "lib/fmt/desksite/desksite.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { DESK_PAGES_EVENT_MOST = WORK_PAGE_PLAN_LOADED_BYTES + WORK_PAGE_STEPS_TAIL_MAX };

typedef enum desk_pages_where {
    DESK_PAGES_GOOD = 0,
    DESK_PAGES_PLAN_REFUSED,
    DESK_PAGES_SITE_REFUSED,
    DESK_PAGES_NOT_OF_SITE,
    DESK_PAGES_EMPTY_SCREEN,
    DESK_PAGES_START_ELSEWHERE,
    DESK_PAGES_OPEN_WITHOUT_CLICK,
    DESK_PAGES_LEFT_AFTER_TYPING,
    DESK_PAGES_NO_HASH
} desk_pages_where;

typedef struct desk_pages_error {
    desk_pages_where where;
    uint32_t reason;
    uint32_t line;
} desk_pages_error;

typedef struct desk_pages_plan {
    deskplan_t plan;
    desksite_t site;
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    bool ready;
} desk_pages_plan;

typedef struct desk_pages_port {
    evhost *host;
    ports_clock_t mono;
    const qmp_sys *sys;
    void *sys_context;
    core_str_t socket_path;
    uint16_t system;
} desk_pages_port;

typedef struct desk_pages {
    desk_pages_plan loaded;
    pageread reader;
    bool ready;
} desk_pages;

extern const char desk_pages_start_link[];

__attribute__((warn_unused_result)) bool desk_pages_load(desk_pages_plan *out, core_str_t plan_text, core_str_t site_text, desk_pages_error *error);
__attribute__((warn_unused_result)) desk_pages_error desk_pages_order(const deskplan_t *plan);
__attribute__((warn_unused_result)) bool desk_pages_own_test(const desk_pages_plan *loaded);
__attribute__((warn_unused_result)) uint32_t desk_pages_event(const desk_pages_plan *loaded, unsigned char bytes[DESK_PAGES_EVENT_MOST]);
__attribute__((warn_unused_result)) bool desk_pages_compose(const desk_pages_plan *loaded, const work_page_asked *asked, pageread_question *question);

__attribute__((warn_unused_result)) bool desk_pages_init(desk_pages *pages, const desk_pages_port *port);
void desk_pages_fill(void *context, const evhost_delivery *event, pageread_question *question);

#endif

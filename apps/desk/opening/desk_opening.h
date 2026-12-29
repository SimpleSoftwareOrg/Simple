#ifndef APPS_DESK_OPENING_DESK_OPENING_H
#define APPS_DESK_OPENING_DESK_OPENING_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/desk/keys/desk_keys.h"
#include "apps/desk/link/desk_link.h"
#include "apps/desk/pages/desk_pages.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

typedef struct desk_opening_port {
    void *context;
    desk_link_answer (*write)(void *context, const desk_pages_plan *loaded, const desk_link_pair *wanted);
} desk_opening_port;

typedef struct desk_opening {
    work_page_link_wanted link;
    uint64_t release_num;
    uint32_t release_run;
    uint8_t release_wanted;
    uint8_t button_down;
    uint8_t link_wanted;
    uint8_t reserved;
} desk_opening;

__attribute__((warn_unused_result)) bool desk_opening_note(desk_opening *opening, desk_app_keys *keys, uint16_t kind, ev_bytes payload);
__attribute__((warn_unused_result)) bool desk_opening_released(const desk_opening *opening, const desk_app_keys *keys, work_page_released *released);
__attribute__((warn_unused_result)) bool desk_opening_link(desk_opening *opening, const desk_opening_port *port, const desk_pages_plan *loaded,
                                                           work_page_link_written *written);

#endif

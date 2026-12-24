#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/tests/pageserve_kit.h"

pageserve_kit_club pageserve_kit_asked;

static pageserve_person pageserve_kit_person(void *context, core_str_t email) {
    const pageserve_kit_club *club = context;
    (void)email;
    return club->person;
}

static bool pageserve_kit_begin(void *context, const pageserve_ask *ask) {
    pageserve_kit_club *club = context;
    (void)ask;
    club->begins++;
    return true;
}

static pageserve_step pageserve_kit_step(void *context, core_buf_t *lines) {
    pageserve_kit_club *club = context;
    club->steps++;
    core_buf_put_str(lines, core_str_from_cstr("{}\n"));
    return PAGESERVE_DONE;
}

static void pageserve_kit_drop(void *context) {
    pageserve_kit_club *club = context;
    club->drops++;
}

static core_str_t pageserve_kit_page_name(void *context) {
    (void)context;
    return core_str_from_cstr("tonight");
}

pageserve_asks pageserve_kit_asks(void) {
    return (pageserve_asks){.context = &pageserve_kit_asked, .person = pageserve_kit_person, .begin = pageserve_kit_begin,
                            .step = pageserve_kit_step, .drop = pageserve_kit_drop, .page_name = pageserve_kit_page_name};
}

void pageserve_kit_asks_reset(void) {
    memset(&pageserve_kit_asked, 0, sizeof pageserve_kit_asked);
}

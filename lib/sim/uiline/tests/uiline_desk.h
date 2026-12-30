#ifndef LIB_SIM_UILINE_TESTS_UILINE_DESK_H
#define LIB_SIM_UILINE_TESTS_UILINE_DESK_H

#include "lib/drv/uistream/uistream.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/uiline/uiline.h"

enum {
    UILINEDESK_RECEIVED = EV_SCOPE_KINDS,
    UILINEDESK_REFUSED,
    UILINEDESK_CLOSED,
    UILINEDESK_ISSUER,
    UILINEDESK_UI_OPENED,
    UILINEDESK_UI_ACTION,
    UILINEDESK_UI_CLOSED
};

enum { UILINEDESK_SCREEN_BYTES = 40960 };

typedef struct uilinedesk_view {
    uint64_t count;
    uint64_t opened;
    uint64_t closed;
    uint64_t last_reason;
} uilinedesk_view;

extern hostsim uilinedesk_sim;
extern uiline uilinedesk_line;
extern const char uilinedesk_path[];

__attribute__((warn_unused_result)) const evhost_config *uilinedesk_hosting(void);
__attribute__((warn_unused_result)) bool uilinedesk_open(uint32_t pad, uint64_t seed);
__attribute__((warn_unused_result)) int32_t uilinedesk_start(void);
__attribute__((warn_unused_result)) const uilinedesk_view *uilinedesk_view_of(void);

#endif

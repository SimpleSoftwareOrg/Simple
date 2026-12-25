#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "tools/lake/names/names_demo.h"

const lakenames_place names_demo_places[NAMES_DEMO_PLACES] = {
    {&ev_rt_catalog, "lib/rt/evdecl"},
    {&desk_catalog, "systems/demo_kiosk/desk/catalog"},
    {&kiosk_foreign, "systems/demo_kiosk/foreign"},
    {&counts_catalog, "systems/demo_tally/counts/catalog"},
    {&tally_foreign, "systems/demo_tally/foreign"},
    {&demo_mcp_catalog, "systems/demo_front/mcp/catalog"},
};

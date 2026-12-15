#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/system/tests/house_bench.h"

const ev_route house_bench_routes[HOUSE_BENCH_ROUTES] = {
    {.from = HOUSE_BENCH_FRONT, .from_kind = MCP_CALL_REQUEST_6, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALL_REQUEST_6,
     .entry = &call_request_6_entry},
    {.from = HOUSE_BENCH_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_ENDPOINTS_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = HOUSE_BENCH_FRONT, .from_kind = NOTIFY_OPENED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_NOTIFY_OPENED,
     .entry = &notify_opened_entry},
    {.from = HOUSE_BENCH_FRONT, .from_kind = NOTIFY_REJECTED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_NOTIFY_REJECTED,
     .entry = &notify_rejected_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = PEOPLE_ADDED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_PEOPLE_ADDED,
     .entry = &people_added_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = PEOPLE_NAMED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_PEOPLE_NAMED,
     .entry = &people_named_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = PEOPLE_EMAIL_SET, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_PEOPLE_EMAIL_SET,
     .entry = &people_email_set_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = PEOPLE_REMOVED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_PEOPLE_REMOVED,
     .entry = &people_removed_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = PEOPLE_OWNERS_SEEDED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED,
     .entry = &people_owners_seeded_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_EVENT_SET, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALENDAR_EVENT_SET,
     .entry = &calendar_event_set_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_EVENT_NAMED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALENDAR_EVENT_NAMED,
     .entry = &calendar_event_named_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_EVENT_SLUGGED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALENDAR_EVENT_SLUGGED,
     .entry = &calendar_event_slugged_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_EVENT_REMOVED, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALENDAR_EVENT_REMOVED,
     .entry = &calendar_event_removed_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_SERIES_SET, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_CALENDAR_SERIES_SET,
     .entry = &calendar_series_set_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_EVENT_SERIES_SET, .into = HOUSE_BENCH_HOUSE,
     .into_kind = HOUSE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .entry = &calendar_event_series_set_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = CALENDAR_SERIES_REMOVED, .into = HOUSE_BENCH_HOUSE,
     .into_kind = HOUSE_FOREIGN_CALENDAR_SERIES_REMOVED, .entry = &calendar_series_removed_entry},
    {.from = HOUSE_BENCH_VENUE, .from_kind = STAFF_CONTRACTS_ROLE_SET, .into = HOUSE_BENCH_HOUSE, .into_kind = HOUSE_FOREIGN_STAFF_CONTRACTS_ROLE_SET,
     .entry = &staff_contracts_role_set_entry},
    {.from = HOUSE_BENCH_HOUSE, .from_kind = KNOWHOW_CALL_REPLY, .into = HOUSE_BENCH_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = HOUSE_BENCH_HOUSE, .from_kind = KNOWHOW_DECLARE_ROW, .into = HOUSE_BENCH_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = HOUSE_BENCH_HOUSE, .from_kind = CASES_CALL_REPLY, .into = HOUSE_BENCH_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = HOUSE_BENCH_HOUSE, .from_kind = CASES_DECLARE_ROW, .into = HOUSE_BENCH_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = HOUSE_BENCH_HOUSE, .from_kind = HOUSE_FOREIGN_NOTIFY_RAISE, .into = HOUSE_BENCH_FRONT, .into_kind = NOTIFY_RAISE,
     .entry = &notify_raise_entry},
};

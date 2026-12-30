#ifndef APPS_CLUB_APP_CLUB_SCREENS_ROUTES_H
#define APPS_CLUB_APP_CLUB_SCREENS_ROUTES_H

    {.from = CLUB_FRONT, .from_kind = MCP_CALL_REQUEST_9, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_CALL_REQUEST_9, .entry = &call_request_9_entry},
    {.from = CLUB_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_ENDPOINTS_VERDICT, .entry = &endpoints_verdict_entry},
    {.from = CLUB_SCREENS, .from_kind = SCREENS_CALL_REPLY, .into = CLUB_FRONT,
     .into_kind = MCP_CALL_REPLY, .entry = &call_reply_entry},
    {.from = CLUB_SCREENS, .from_kind = SCREENS_DECLARE_ROW, .into = CLUB_FRONT,
     .into_kind = MCP_DECLARE_ROW, .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_ADDED, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_PEOPLE_ADDED, .entry = &people_added_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_NAMED, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_PEOPLE_NAMED, .entry = &people_named_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_EMAIL_SET, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_PEOPLE_EMAIL_SET, .entry = &people_email_set_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_REMOVED, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_PEOPLE_REMOVED, .entry = &people_removed_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_OWNERS_SEEDED, .into = CLUB_SCREENS,
     .into_kind = SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED, .entry = &people_owners_seeded_entry, .backfill = true},

#endif

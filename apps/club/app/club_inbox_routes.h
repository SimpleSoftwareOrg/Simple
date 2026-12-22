#ifndef APPS_CLUB_APP_CLUB_INBOX_ROUTES_H
#define APPS_CLUB_APP_CLUB_INBOX_ROUTES_H

    {.from = CLUB_FRONT, .from_kind = MCP_CALL_REQUEST_8, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_CALL_REQUEST_8, .entry = &call_request_8_entry},
    {.from = CLUB_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_ENDPOINTS_VERDICT, .entry = &endpoints_verdict_entry},
    {.from = CLUB_INBOX, .from_kind = MAIL_CALL_REPLY, .into = CLUB_FRONT,
     .into_kind = MCP_CALL_REPLY, .entry = &call_reply_entry},
    {.from = CLUB_INBOX, .from_kind = MAIL_DECLARE_ROW, .into = CLUB_FRONT,
     .into_kind = MCP_DECLARE_ROW, .entry = &declare_row_entry},
    {.from = CLUB_INBOX, .from_kind = SOURCES_CALL_REPLY, .into = CLUB_FRONT,
     .into_kind = MCP_CALL_REPLY, .entry = &call_reply_entry},
    {.from = CLUB_INBOX, .from_kind = SOURCES_DECLARE_ROW, .into = CLUB_FRONT,
     .into_kind = MCP_DECLARE_ROW, .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_ADDED, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_PEOPLE_ADDED, .entry = &people_added_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_NAMED, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_PEOPLE_NAMED, .entry = &people_named_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_EMAIL_SET, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_PEOPLE_EMAIL_SET, .entry = &people_email_set_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_REMOVED, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_PEOPLE_REMOVED, .entry = &people_removed_entry, .backfill = true},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_OWNERS_SEEDED, .into = CLUB_INBOX,
     .into_kind = INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, .entry = &people_owners_seeded_entry, .backfill = true},
    {.from = CLUB_INBOX, .from_kind = MAIL_WAITING_FOR_POSTING, .into = CLUB_POSTING,
     .into_kind = POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, .entry = &mail_waiting_for_posting_entry},

#endif

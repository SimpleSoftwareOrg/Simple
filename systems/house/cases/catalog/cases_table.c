#include <stddef.h>

#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/cases/catalog/cases_schemas.h"

static const char cases_open_schema[] =
    "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"1 to 160 bytes, no control "
    "characters. Use an alias, never a real name.\"},"
    "\"description\":{\"type\":\"string\",\"description\":\"What happened, at most 16000 bytes; new line and tab "
    "are its only control characters. Name people by alias, never by real name.\"},\"place\":{\"type\":\"string\",\"enum\":"
    "[\"inside\",\"outside\"]},\"night\":{\"type\":\"string\",\"description\":\"The night it happened, YYYY-MM-DD.\"},"
    "\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"investigating\",\"decided\",\"closed\"],\"default\":\"open\"},"
    "\"assignee\":{\"type\":\"integer\",\"description\":\"The directory person who follows the case up.\"},\"reason\":{\"type\":"
    "\"string\",\"enum\":[\"legal evidence\",\"stated\"],\"default\":\"legal evidence\",\"description\":\"Why the case is "
    "kept; stated means the description says why.\"}},\"required\":[\"title\",\"place\"],\"additionalProperties\":false}";

static const char cases_get_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"}},"
    "\"required\":[\"case\"],\"additionalProperties\":false}";

static const char cases_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0}},"
    "\"additionalProperties\":false}";

static const char cases_grant_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"person\":"
    "{\"type\":\"integer\",\"description\":\"The directory person who gets access.\"},\"level\":{\"type\":\"string\",\"enum\":"
    "[\"view\",\"contribute\"],\"default\":\"view\",\"description\":\"view reads the case; contribute also adds entries and "
    "actions.\"},\"until\":{\"type\":\"string\",\"description\":\"The last day of access, YYYY-MM-DD; no end when left out.\"}},"
    "\"required\":[\"case\",\"person\"],\"additionalProperties\":false}";

static const char cases_status_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char cases_revoke_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"person\":"
    "{\"type\":\"integer\",\"description\":\"The directory person whose access ends.\"}},\"required\":[\"case\",\"person\"],"
    "\"additionalProperties\":false}";

const declare_tool cases_rows[CASES_TOOLS] = {
    {.name = "open_case",
     .title = "Open an incident case",
     .description = "Opens an incident case file with a title, a description and the place, and gives it a random number and "
                    "a yearly YYYY-nnn number. Owners only. Cases are kept indefinitely as legal evidence; name people by "
                    "alias, never by real name. Every call is recorded in the case audit. Immediate.",
     .schema = cases_open_schema},
    {.name = "get_case",
     .title = "Show an incident case",
     .description = "Shows a case: title, status, place, night, who opened it and the description; owners also see the yearly "
                    "number and who has access. Owners and the people the case is granted to. Every view is recorded in the "
                    "case audit; it changes nothing else.",
     .schema = cases_get_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_cases",
     .title = "List incident cases",
     .description = "Lists the cases you may see, newest first: number | title | status | place | night. Owners see every "
                    "case, others the cases granted to them. Every list is recorded in the case audit; it changes nothing else.",
     .schema = cases_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "grant_case_access",
     .title = "Grant access to a case",
     .description = "Lets a directory person view a case, or also contribute to it, until an optional last day; at most 16 "
                    "people a case. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_grant_schema},
    {.name = "revoke_case_access",
     .title = "Revoke access to a case",
     .description = "Ends a person's access to a case from their next call. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_revoke_schema},
    {.name = "get_cases_status",
     .title = "Show the state of the case files",
     .description = "Shows how full the case files are: owners see the cases, grants and text bytes against their limits, "
                    "with a warning from 80% full; when a table is full, new entries are refused and the old ones stay. "
                    "Others see how many cases they may see. Recorded in the case audit; it changes nothing else.",
     .schema = cases_status_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_case_person",
     .title = "Make or change a case profile",
     .description = "Makes a profile of a person in the case files, or changes one: an alias such as guest-a, how to recognise "
                    "them and how to reach them. Aliases only, never real names. Owners only. Recorded in the case audit. "
                    "Immediate.",
     .schema = cases_set_person_schema},
    {.name = "get_case_person",
     .title = "Show a case profile",
     .description = "Shows a profile: its alias, description and the cases you may see that it is part of, with its role and "
                    "outcome; owners also see the contacts. Owners, and people granted a case the profile is part of. Every "
                    "view is recorded in the case audit; it changes nothing else.",
     .schema = cases_person_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_case_people",
     .title = "List case profiles",
     .description = "Lists the profiles you may see by alias: owners see every profile, others those of the cases granted to "
                    "them. Every list is recorded in the case audit; it changes nothing else.",
     .schema = cases_page_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_case_role",
     .title = "Set a profile's role in a case",
     .description = "Puts a profile into a case as subject, victim, witness, reporter or staff, changes its role, or takes it "
                    "out with none; at most 32 cases a profile. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_role_schema},
    {.name = "relate_cases",
     .title = "Link two cases",
     .description = "Links two cases as related, or takes the link away. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_relate_schema},
    {.name = "add_case_entry",
     .title = "Add an entry to a case",
     .description = "Adds a dated text entry to a case's timeline: what was seen or said, and by whom it came. Use "
                    "aliases, never real names: entries are never changed or removed. Owners and the people granted contribute "
                    "access. Recorded in the case audit. Immediate.",
     .schema = cases_entry_schema},
    {.name = "list_case_entries",
     .title = "Read a case's entries",
     .description = "Shows a case's entries in the order they were added, with who recorded them and when. Owners and the "
                    "people the case is granted to. Every view is recorded in the case audit; it changes nothing else.",
     .schema = cases_entries_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_case_action",
     .title = "Add or change a case action",
     .description = "Adds a follow-up action to a case, with an optional due day and assignee, or changes one. Use aliases, "
                    "never real names. The owners get a "
                    "notification without any case content on the day an action falls due. Owners and the people granted "
                    "contribute access. Recorded in the case audit. Immediate.",
     .schema = cases_action_schema},
    {.name = "complete_case_action",
     .title = "Complete a case action",
     .description = "Marks an action done with what came of it, or opens it again. Use aliases, never real names. "
                    "Owners and the people granted contribute "
                    "access. Recorded in the case audit. Immediate.",
     .schema = cases_done_schema},
    {.name = "set_case_outcome",
     .title = "Set the outcome for a profile",
     .description = "Records what was decided for a profile of the case: withdrawn, talked, warned, banned or reported. Use "
                    "aliases, never real names. A ban "
                    "has a first and a last night, both included, and covers every event or the series named. A night "
                    "runs from noon to the next noon and has the date it starts on, so a ban until Friday still holds "
                    "early on Saturday. The door sees active bans by alias only. A notification without content marks "
                    "the noon a ban's first night starts and the noon its last night ends. Setting the same outcome "
                    "again corrects it: what is left out stays as it was, so only scope all makes a ban for a series one "
                    "for every event. Another outcome ends the ban. The reply states the result in full: check it. "
                    "Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_outcome_schema},
    {.name = "list_case_bans",
     .title = "List the active bans",
     .description = "Lists the bans active this club night for the door: the alias, the last night, included, and the "
                    "events covered; no case, no description, no contacts. A night runs from noon to the next noon and "
                    "has the date it starts on. Owners and staff. Every list is recorded in the case audit; it changes "
                    "nothing else.",
     .schema = cases_page_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_case_audit",
     .title = "Show the case audit",
     .description = "Shows who looked at or changed the case files, newest first: when, who, what, which case or profile and "
                    "the outcome. Calls that were turned down are kept apart; after 64 in a day by one person the rest are "
                    "one row with a count. It holds the newest 8192 allowed calls and 2048 refused rows, and says since "
                    "when and how many older ones are only in the event log, which keeps every one. Owners only. This view "
                    "is itself recorded in the case audit; it changes nothing else.",
     .schema = cases_audit_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "erase_case_data",
     .title = "Erase a case or a profile",
     .description = "Erases one case or one profile with a reason: no tool shows it afterwards, its access ends and its bans no "
                    "longer show. It cannot be undone. The record stays in the event log and its backups. Cases are kept as "
                    "legal evidence, so erase only on an owner's explicit decision: without the exact confirm text nothing is "
                    "erased. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_erase_schema,
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "export_case",
     .title = "Make a case export",
     .description = "Makes one case's export, a text file to print or pass on: the case, its people by alias, outcomes, entries, actions "
                    "and a list of its files with their SHA-256. Contacts are left out and staff appear as a number. The owner downloads "
                    "it on the /media page; it is gone after 24 hours at the latest, or at the next restart. Entries are copied as they "
                    "were typed: tell the owner to check them for real names first. Owners only. Recorded in the case audit.",
     .schema = cases_export_schema},
};

const declare_table cases_table = {
    .tools = cases_rows,
    .tool_count = CASES_TOOLS,
};

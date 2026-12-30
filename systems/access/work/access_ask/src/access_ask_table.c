#include "systems/access/work/access_ask/access_ask.h"

static const declare_tool access_ask_rows[ACCESS_TOOL_COUNT] = {
    {.name = "people_list",
     .title = "List people",
     .description = "Lists the people who may sign in to this system, starting after an optional person number.",
     .schema = "{\"type\":\"object\",\"properties\":{\"after\":{\"type\":\"integer\",\"minimum\":0,"
               "\"maximum\":9223372036854775807,\"description\":\"Optional cursor to continue after.\"}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "teams_list",
     .title = "List teams",
     .description = "Lists which people belong to which project teams, starting after an optional cursor.",
     .schema = "{\"type\":\"object\",\"properties\":{\"after\":{\"type\":\"integer\",\"minimum\":0,"
               "\"maximum\":9223372036854775807,\"description\":\"Optional cursor to continue after.\"}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "invitations_list",
     .title = "List invitations",
     .description = "Lists the open invitations for new people.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "invite",
     .title = "Invite page",
     .description = "Answers the address of the invitation page; it creates no invitation and returns no code.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "invitation_withdraw",
     .title = "Withdraw an invitation",
     .description = "Withdraws an open invitation so it can no longer be used.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invitation\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Invitation number.\"}},\"required\":[\"invitation\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "person_remove",
     .title = "Remove a person",
     .description = "Removes a person from the system. The last owner who can sign in cannot be removed.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Person number.\"}},\"required\":[\"person\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "owner_accept",
     .title = "Accept an owner",
     .description = "Asks to accept a member whose address is on the owners' list as an owner. "
                    "This only asks: nothing happens before an owner has touched a passkey for it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Person number.\"}},\"required\":[\"person\"],"
               "\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "team_add",
     .title = "Add to a team",
     .description = "Asks to place a person in the team of a project. "
                    "This only asks: nothing happens before an owner has touched a passkey for it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Person number.\"},\"project\":{\"type\":\"integer\","
               "\"minimum\":1,\"maximum\":4294967295,\"description\":\"Project number.\"}},"
               "\"required\":[\"person\",\"project\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "team_take_out",
     .title = "Remove from a team",
     .description = "Removes a person from the team of a project.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Person number.\"},\"project\":{\"type\":\"integer\","
               "\"minimum\":1,\"maximum\":4294967295,\"description\":\"Project number.\"}},"
               "\"required\":[\"person\",\"project\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "passkeys_list",
     .title = "List passkeys",
     .description = "Lists the caller's own passkeys.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "passkey_remove",
     .title = "Remove a passkey",
     .description = "Removes one of the caller's own passkeys when the passkey rules allow it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"passkey\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Passkey number.\"}},\"required\":[\"passkey\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "sessions_list",
     .title = "List sessions",
     .description = "Lists the caller's own open sessions.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "session_end",
     .title = "End a session",
     .description = "Ends one of the caller's own open sessions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"session\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":4294967295,\"description\":\"Session number.\"}},\"required\":[\"session\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "acts_list",
     .title = "List open acts",
     .description = "Lists open acts waiting for a touch, starting after an optional act number.",
     .schema = "{\"type\":\"object\",\"properties\":{\"after\":{\"type\":\"integer\",\"minimum\":0,"
               "\"maximum\":9223372036854775807,\"description\":\"Optional cursor to continue after.\"}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "act_refuse",
     .title = "Refuse an act",
     .description = "Refuses an open act that has not been agreed to yet.",
     .schema = "{\"type\":\"object\",\"properties\":{\"act\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":9223372036854775807,\"description\":\"Act number.\"}},\"required\":[\"act\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "keys_list",
     .title = "List keys",
     .description = "Lists keys with their names, versions and use, starting after an optional cursor.",
     .schema = "{\"type\":\"object\",\"properties\":{\"after\":{\"type\":\"integer\",\"minimum\":0,"
               "\"maximum\":9223372036854775807,\"description\":\"Optional cursor to continue after.\"}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "openers_list",
     .title = "List openers",
     .description = "Lists the machines and paper openers that may unlock the keyring.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "opener_machine_in",
     .title = "Add a machine opener",
     .description = "Asks to let a machine opener in using its public age key. "
                    "This only asks: nothing happens before an owner has touched a passkey for it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"machine\":{\"type\":\"integer\",\"minimum\":0,"
               "\"maximum\":65535,\"description\":\"Machine number.\"},\"public_part\":{\"type\":\"string\","
               "\"minLength\":8,\"maxLength\":2560,\"description\":\"Public age1pq1 key.\"}},"
               "\"required\":[\"machine\",\"public_part\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "opener_take_out",
     .title = "Remove a machine opener",
     .description = "Asks to take a machine opener out because it is gone or was stolen. "
                    "This only asks: nothing happens before an owner has touched a passkey for it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"opener\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":32,\"description\":\"Opener number.\"},\"why\":{\"type\":\"string\","
               "\"enum\":[\"gone\",\"stolen\"],\"description\":\"Why it is taken out.\"}},"
               "\"required\":[\"opener\",\"why\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "opener_replace_paper",
     .title = "Replace the paper opener",
     .description = "Asks to replace the paper opener with a new public age key. "
                    "This only asks: nothing happens before an owner has touched a passkey for it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"opener\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":32,\"description\":\"Paper opener number.\"},\"public_part\":{\"type\":\"string\","
               "\"minLength\":8,\"maxLength\":2560,\"description\":\"Public age1pq1 key.\"}},"
               "\"required\":[\"opener\",\"public_part\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "content_open",
     .title = "Open protected content",
     .description = "Records a request to open protected content of one event for a stated reason.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event\":{\"type\":\"integer\",\"minimum\":1,"
               "\"maximum\":9223372036854775807,\"description\":\"Event number.\"},\"system\":{\"type\":\"integer\","
               "\"minimum\":1,\"maximum\":16,\"description\":\"System number.\"},\"kind\":{\"type\":\"integer\","
               "\"minimum\":0,\"maximum\":65534,\"description\":\"Optional event kind.\"},\"why\":{\"type\":\"string\","
               "\"enum\":[\"find\",\"complaint\",\"check\"],\"description\":\"Why it is opened.\"}},"
               "\"required\":[\"event\",\"system\",\"why\"],\"additionalProperties\":false}",
     .annotations = 0},
};

const declare_table access_ask_table = {.tools = access_ask_rows, .tool_count = ACCESS_TOOL_COUNT};

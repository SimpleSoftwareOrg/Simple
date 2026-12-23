#include "systems/inbox/sources/catalog/sources_catalog.h"

const declare_tool sources_submit_rows[SOURCES_SUBMIT_TOOLS] = {
    {.name = "inbox_submit",
     .title = "Submit notification mail",
     .description = "Submits one extracted notification mail message to the inbox using a pre-uploaded body blob refe"
                    "rence. Accepts 64-character lowercase hex digests only for message_id, sender, and thread (keyed o"
                    "r plain SHA-256 computed by the worker). Returns stored, known, or a refusal.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"message_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":64,"
               "\"pattern\":\"^([0-9a-f]{32}|[0-9a-f]{64})$\"},"
               "\"time_utc\":{\"type\":\"integer\",\"minimum\":0},"
               "\"sender\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"thread\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1048576}},"
               "\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false}},"
               "\"required\":[\"site\",\"message_id\",\"time_utc\",\"sender\",\"thread\",\"text_blob\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "inbox_known",
     .title = "Check known notification mails",
     .description = "Checks which of up to 32 message_id digests (64 lowercase hex characters each) for one site are a"
                    "lready inside the dedup window. Returns one bit per id ('1' known, '0' unknown) in input order an"
                    "d stores nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"message_ids\":{\"type\":\"array\",\"maxItems\":32,"
               "\"items\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"}}},"
               "\"required\":[\"site\",\"message_ids\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "inbox_source_settings",
     .title = "Read inbox source settings",
     .description = "Returns bounded settings, enabled flags, caller counts, and setup audit counts for all inbox "
                    "sources with no personal data. Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "inbox_source_set",
     .title = "Configure an inbox source",
     .description = "Switches one source on or off and updates its bounded settings (telegram, reviews, hooks, or "
                    "submit). Reviews need account_id and location_id, the two numbers of the business profile. "
                    "Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"source\":{\"type\":\"string\",\"enum\":[\"telegram\",\"reviews\",\"hooks\",\"submit\"]},"
               "\"enabled\":{\"type\":\"boolean\"},"
               "\"period_s\":{\"type\":\"integer\",\"minimum\":10,\"maximum\":86400},"
               "\"timeout_s\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":60},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
               "\"cold_start_days\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":90},"
               "\"account_id\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32,\"pattern\":\"^[0-9]+$\"},"
               "\"location_id\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32,\"pattern\":\"^[0-9]+$\"},"
               "\"dm_window_s\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":31536000},"
               "\"comment_window_s\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":31536000},"
               "\"rate_per_hour\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":256},"
               "\"max_text_bytes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1048576}},"
               "\"required\":[\"source\"],\"additionalProperties\":false}"},
    {.name = "inbox_caller_add",
     .title = "Add an inbox source caller",
     .description = "Adds a submit worker person or site mark, a webhook own-account hash, or a telegram chat hash "
                    "(hashes only, never raw ids). Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"source\":{\"type\":\"string\",\"enum\":[\"telegram\",\"hooks\",\"submit\"]},"
               "\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"site\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"product\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2},"
               "\"account_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"chat_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"}},"
               "\"required\":[\"source\"],\"additionalProperties\":false}"},
    {.name = "inbox_caller_remove",
     .title = "Remove an inbox source caller",
     .description = "Removes a submit worker person or site mark, a webhook own-account hash, or a telegram chat "
                    "hash. Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"source\":{\"type\":\"string\",\"enum\":[\"telegram\",\"hooks\",\"submit\"]},"
               "\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"site\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"product\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2},"
               "\"account_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"chat_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"}},"
               "\"required\":[\"source\"],\"additionalProperties\":false}"},
};

const declare_table sources_submit_table = {
    .tools = sources_submit_rows,
    .tool_count = SOURCES_SUBMIT_TOOLS,
};

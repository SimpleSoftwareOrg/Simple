#include "systems/inbox/sources/catalog/sources_catalog.h"

const declare_tool sources_submit_rows[SOURCES_SUBMIT_TOOLS] = {
    {.name = "inbox_submit",
     .title = "Submit notification mail",
     .description = "Submits one extracted notification mail message to the inbox using a pre-uploaded body blob refe"
                    "rence. Accepts 64-character lowercase hex digests only for message_id, sender, and thread (keyed o"
                    "r plain SHA-256 computed by the worker). Returns stored, known, or a refusal.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"message_id\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"time_utc\":{\"type\":\"integer\",\"minimum\":0},"
               "\"sender\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"thread\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,"
               "\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64},"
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
};

const declare_table sources_submit_table = {
    .tools = sources_submit_rows,
    .tool_count = SOURCES_SUBMIT_TOOLS,
};

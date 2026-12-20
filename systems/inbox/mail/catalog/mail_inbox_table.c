#include "systems/inbox/mail/catalog/mail_catalog.h"

const declare_tool mail_inbox_rows[MAIL_INBOX_TOOLS] = {
    {.name = "inbox_waiting",
     .title = "List waiting inbox threads",
     .description = "Lists threads waiting for a person, oldest first, with channel, count, newest time, answer window "
                    "close time, and approval flag. Long lists return a blob reference. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "inbox_get",
     .title = "Get one inbox thread",
     .description = "Returns small metadata fields for one thread and, for each text, a blob reference and fate. Never "
                    "returns text bytes inline. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048}},"
               "\"required\":[\"thread_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "inbox_seen",
     .title = "Mark inbox messages seen",
     .description = "Marks waiting messages in a thread (or one message_id) as seen. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"message_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"}},"
               "\"required\":[\"thread_id\"],\"additionalProperties\":false}"},
    {.name = "inbox_dismiss",
     .title = "Dismiss inbox messages",
     .description = "Marks waiting messages in a thread (or one message_id) as dismissed. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"message_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"}},"
               "\"required\":[\"thread_id\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_draft",
     .title = "Draft a person reply",
     .description = "Creates a reply draft authored by a person using a pre-uploaded text blob reference. Every call "
                    "is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"nonce\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1048576}},"
               "\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false}},"
               "\"required\":[\"thread_id\",\"nonce\",\"text_blob\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_draft_model",
     .title = "Record a model reply draft",
     .description = "Records a reply draft authored by a model with the disclosure flag set, using a text blob "
                    "reference. Allowed only for callers allowed to draft. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"nonce\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1048576}},"
               "\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false}},"
               "\"required\":[\"thread_id\",\"nonce\",\"text_blob\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_rewrite",
     .title = "Rewrite a reply draft",
     .description = "Rewrites a reply draft as a person with a new text blob hash, clearing the disclosure flag. "
                    "Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"reply_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1048576}},"
               "\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false}},"
               "\"required\":[\"reply_id\",\"text_blob\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_approve",
     .title = "Approve a reply draft",
     .description = "Approves a reply revision for the exact expected hash inside the answer window. Owners only. "
                    "Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"reply_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"expected_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"},"
               "\"revision\":{\"type\":\"integer\",\"minimum\":1}},"
               "\"required\":[\"reply_id\",\"expected_hash\",\"revision\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_withdraw",
     .title = "Withdraw a reply",
     .description = "Withdraws a drafted, approved, ready, or failed reply. Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"reply_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"}},"
               "\"required\":[\"reply_id\"],\"additionalProperties\":false}"},
    {.name = "inbox_reply_resolve",
     .title = "Resolve an unknown reply outcome",
     .description = "Resolves a reply whose send outcome is unknown as sent or not_sent. Accepts an optional 64-hex "
                    "far_id_hash digest. Owners only. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"reply_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"resolution\":{\"type\":\"string\",\"enum\":[\"sent\",\"not_sent\"]},"
               "\"far_id_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64,\"pattern\":\"^[0-9a-f]{64}$\"}},"
               "\"required\":[\"reply_id\",\"resolution\"],\"additionalProperties\":false}"},
    {.name = "inbox_audit",
     .title = "Read the inbox access audit",
     .description = "Lists metadata-only inbox audit rows (allowed or refused window), newest first. Owners only. "
                    "Long lists return a blob reference. Every call is audited.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"show\":{\"type\":\"string\",\"enum\":[\"allowed\",\"refused\"]},"
               "\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"thread_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"action\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":11},"
               "\"from_day\":{\"type\":\"integer\"},"
               "\"to_day\":{\"type\":\"integer\"},"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048}},"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table mail_inbox_table = {
    .tools = mail_inbox_rows,
    .tool_count = MAIL_INBOX_TOOLS,
};

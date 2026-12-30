#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_INBOX_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_INBOX_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_inbox[] = {
    {.action = "inbox.waiting", .kind = MAY_OWN},
    {.action = "inbox.get", .kind = MAY_OWN},
    {.action = "inbox.seen", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.dismiss", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_draft", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_draft_model", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_rewrite", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_approve", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_withdraw", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.reply_resolve", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.audit", .kind = MAY_OWN},
    {.action = "inbox.settings", .kind = MAY_OWN},
    {.action = "inbox.access_grant", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.access_revoke", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.window_set", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.retention_set", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.erase_thread", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.link_thread_person", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.unlink_thread_person", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.submit", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.known", .kind = MAY_OWN},
    {.action = "inbox.source_settings", .kind = MAY_OWN},
    {.action = "inbox.source_set", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.caller_add", .kind = MAY_OWN, .writes = 1},
    {.action = "inbox.caller_remove", .kind = MAY_OWN, .writes = 1},
};

static const front_why front_whys_inbox[] = {
    {.action = "inbox.waiting", .why = "The inbox knows who may answer guests."},
    {.action = "inbox.get", .why = "The inbox knows who may read which thread."},
    {.action = "inbox.seen", .why = "The inbox knows who may answer guests."},
    {.action = "inbox.dismiss", .why = "The inbox knows who may answer guests."},
    {.action = "inbox.reply_draft", .why = "The inbox knows who may write an answer."},
    {.action = "inbox.reply_draft_model", .why = "The inbox knows who may write an answer."},
    {.action = "inbox.reply_rewrite", .why = "The inbox knows who may let an answer out."},
    {.action = "inbox.reply_approve", .why = "The inbox knows who may let an answer out."},
    {.action = "inbox.reply_withdraw", .why = "The inbox knows who may let an answer out."},
    {.action = "inbox.reply_resolve", .why = "The inbox knows who may say what became of an answer."},
    {.action = "inbox.audit", .why = "The inbox knows who may see who looked."},
    {.action = "inbox.settings", .why = "The inbox knows who may see its settings."},
    {.action = "inbox.access_grant", .why = "The inbox knows who may let others in."},
    {.action = "inbox.access_revoke", .why = "The inbox knows who may let others in."},
    {.action = "inbox.window_set", .why = "The inbox knows who may change its settings."},
    {.action = "inbox.retention_set", .why = "The inbox knows who may say how long threads are kept."},
    {.action = "inbox.erase_thread", .why = "The inbox knows who may erase."},
    {.action = "inbox.link_thread_person", .why = "The inbox knows who may tie a thread to a person."},
    {.action = "inbox.unlink_thread_person", .why = "The inbox knows who may tie a thread to a person."},
    {.action = "inbox.submit", .why = "The inbox knows the programs that bring messages."},
    {.action = "inbox.known", .why = "The inbox knows the programs that bring messages."},
    {.action = "inbox.source_settings", .why = "The inbox knows who may see its settings."},
    {.action = "inbox.source_set", .why = "The inbox knows who may switch a source."},
    {.action = "inbox.caller_add", .why = "The inbox knows who may name a program that brings messages."},
    {.action = "inbox.caller_remove", .why = "The inbox knows who may name a program that brings messages."},
};

#endif

#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_INBOX_STUB_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_INBOX_STUB_H

#include "systems/posting/foreign/posting_foreign.h"

static const ev_subsystem posting_inbox_stub_subsystems[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = NULL, .instance_count = 0}};

static const ev_kind_ref posting_inbox_stub_inputs[] = {
    {MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry}};

static const ev_system posting_inbox_stub = {
    .name = "inboxstub", .subsystems = posting_inbox_stub_subsystems, .subsystem_count = 1,
    .inputs = posting_inbox_stub_inputs, .input_count = 1,
    .step_bytes = 65536, .inbox_bytes = 65536, .inbox_inputs = 1};

#endif

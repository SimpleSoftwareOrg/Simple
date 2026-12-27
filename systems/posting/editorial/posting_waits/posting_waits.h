#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WAITS_POSTING_WAITS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WAITS_POSTING_WAITS_H

#include "systems/posting/editorial/posting_facts/posting_facts.h"

void posting_view_note_waiting(const posting_view_facts *facts);
bool posting_waits_own_pub(const posting_view_facts *facts, const posts_entry *entry);

#endif

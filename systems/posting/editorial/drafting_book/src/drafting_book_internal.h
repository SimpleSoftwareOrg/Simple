#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_SRC_DRAFTING_BOOK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_SRC_DRAFTING_BOOK_INTERNAL_H

#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/drafting_book/drafting_book_fold.h"

__attribute__((warn_unused_result)) drafting_slot drafting_find_slot_to_free(const drafting_state *state, const posting_event_fact *fact);
__attribute__((warn_unused_result)) bool drafting_event_has_undrafted_route(const drafting_state *state, const drafting_event *event);

#endif

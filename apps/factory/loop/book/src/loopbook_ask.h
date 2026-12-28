#ifndef APPS_FACTORY_LOOP_BOOK_SRC_LOOPBOOK_ASK_H
#define APPS_FACTORY_LOOP_BOOK_SRC_LOOPBOOK_ASK_H

#include "apps/factory/loop/book/loopbook.h"

bool loopbook_take_names(loopbook_ticket *ticket, const loopevent *event);
void loopbook_answers(loopbook_ticket *ticket, const loopevent *event);
bool loopbook_beside(loopbook *book, loopbook_ticket *ticket, const loopevent *event);
bool loopbook_kept(loopbook *book, loopbook_ticket *ticket, const loopevent *event);
bool loopbook_taken_back(loopbook *book, loopbook_ticket *ticket, const loopevent *event);

#endif

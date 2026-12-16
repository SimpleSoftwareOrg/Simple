#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ARTICLES_SRC_HOUSE_ARTICLES_GLUE_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ARTICLES_SRC_HOUSE_ARTICLES_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/shared/house_articles/house_articles.h"

void house_articles_book_on_article_set(house_articles_book *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail);

#endif

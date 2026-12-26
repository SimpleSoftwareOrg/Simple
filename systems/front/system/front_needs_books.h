#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_BOOKS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_BOOKS_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_books[] = {
    {.action = "books.accounts", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "books.set_account", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "books.submit_statement", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "books.submit_lines", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "books.lines", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "books.suggest", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "books.apply_suggestions", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "books.match", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "books.unmatch", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "books.void", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
};

static const front_why front_whys_books[] = {
    {.action = "books.accounts", .why = "Shows accounts and their balances."},
    {.action = "books.set_account", .why = "Changes the list of accounts."},
    {.action = "books.submit_statement", .why = "Adds a statement to the books."},
    {.action = "books.submit_lines", .why = "Adds bank lines to the books."},
    {.action = "books.lines", .why = "Shows bank lines and lines of the cash book, wages to a person among them."},
    {.action = "books.suggest", .why = "Shows bank lines and lines of the cash book, wages to a person among them."},
    {.action = "books.apply_suggestions", .why = "Explains money in the books and shows bank and cash lines, wages among them."},
    {.action = "books.match", .why = "Explains money in the books and shows bank and cash lines, wages among them."},
    {.action = "books.unmatch", .why = "Takes an explanation back and shows bank and cash lines, wages among them."},
    {.action = "books.void", .why = "Takes a line or a statement out and shows bank lines, wages among them."},
};

#endif

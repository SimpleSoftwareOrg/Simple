#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_INVOICES_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_INVOICES_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_invoices[] = {
    {.action = "invoices.submit_file", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "invoices.list_files", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "invoices.submit_reading", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "invoices.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "invoices.get", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "invoices.correct", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "invoices.link_payment", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "invoices.unlink_payment", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "invoices.mark_not_invoice", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
};

static const front_why front_whys_invoices[] = {
    {.action = "invoices.submit_file", .why = "Adds a paper to the invoices."},
    {.action = "invoices.list_files", .why = "Shows which papers wait to be read."},
    {.action = "invoices.submit_reading", .why = "Writes what an invoice says, its account number too."},
    {.action = "invoices.list", .why = "Shows what is owed to whom."},
    {.action = "invoices.get", .why = "Shows one invoice, and lines of the cash book that may have paid it."},
    {.action = "invoices.correct", .why = "Changes what will be paid and to which account."},
    {.action = "invoices.link_payment", .why = "Says how an invoice was paid; the answer can name a line of the cash book."},
    {.action = "invoices.unlink_payment", .why = "Makes an invoice count as unpaid again."},
    {.action = "invoices.mark_not_invoice", .why = "Takes a paper out of what is owed."},
};

#endif

#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_KNOWHOW_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_KNOWHOW_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_knowhow[] = {
    {.action = "knowhow.status", .kind = MAY_OWN},
    {.action = "knowhow.create", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.update", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.get", .kind = MAY_OWN},
    {.action = "knowhow.list", .kind = MAY_OWN},
    {.action = "knowhow.search", .kind = MAY_OWN},
    {.action = "knowhow.history", .kind = MAY_OWN},
    {.action = "knowhow.restore", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.link", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.check", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.archive", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.require", .kind = MAY_OWN, .writes = 1},
    {.action = "knowhow.read", .kind = MAY_OWN, .writes = 1},
};

static const front_why front_whys_knowhow[] = {
    {.action = "knowhow.status", .why = "The know-how knows who reads it."},
    {.action = "knowhow.create", .why = "The know-how knows who may write."},
    {.action = "knowhow.update", .why = "The know-how knows who may write."},
    {.action = "knowhow.get", .why = "The know-how knows which article is for whom."},
    {.action = "knowhow.list", .why = "The know-how knows which article is for whom."},
    {.action = "knowhow.search", .why = "The know-how knows which article is for whom."},
    {.action = "knowhow.history", .why = "The know-how knows which article is for whom."},
    {.action = "knowhow.restore", .why = "The know-how knows who may write."},
    {.action = "knowhow.link", .why = "The know-how knows who may write."},
    {.action = "knowhow.check", .why = "The know-how knows who may write."},
    {.action = "knowhow.archive", .why = "The know-how knows who may write."},
    {.action = "knowhow.require", .why = "The know-how knows who may ask others to read."},
    {.action = "knowhow.read", .why = "Everybody confirms only their own reading."},
};

#endif

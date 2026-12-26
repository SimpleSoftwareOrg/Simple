#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_FEEDBACK_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_FEEDBACK_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_feedback[] = {
    {.action = "feedback.request", .kind = MAY_OWN, .writes = 1},
    {.action = "feedback.report", .kind = MAY_OWN, .writes = 1},
    {.action = "feedback.list", .kind = MAY_OWN},
    {.action = "feedback.get", .kind = MAY_OWN},
    {.action = "feedback.comment", .kind = MAY_OWN, .writes = 1},
    {.action = "feedback.edit", .kind = MAY_OWN, .writes = 1},
    {.action = "feedback.withdraw", .kind = MAY_OWN, .writes = 1},
    {.action = "feedback.set_status", .kind = MAY_OWN, .writes = 1},
};

static const front_why front_whys_feedback[] = {
    {.action = "feedback.request", .why = "A wish belongs to the person who writes it."},
    {.action = "feedback.report", .why = "A report belongs to the person who writes it."},
    {.action = "feedback.list", .why = "The wishes are kept by their own system."},
    {.action = "feedback.get", .why = "The wishes are kept by their own system."},
    {.action = "feedback.comment", .why = "The system of the wishes says who may comment."},
    {.action = "feedback.edit", .why = "Only the author changes a wish, which its system knows."},
    {.action = "feedback.withdraw", .why = "Only the author takes a wish back, which its system knows."},
    {.action = "feedback.set_status", .why = "The system of the wishes says who may move one."},
};

#endif

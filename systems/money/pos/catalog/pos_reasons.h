#ifndef SYSTEMS_MONEY_POS_CATALOG_POS_REASONS_H
#define SYSTEMS_MONEY_POS_CATALOG_POS_REASONS_H

#include "systems/money/pos/catalog/pos_limits.h"

static const char POS_REASON_UNKNOWN_VALUE[POS_REASON_BYTES] = "the POS answer carried a value this server does not know";
static const char POS_REASON_TAKEN[] = "the POS gave it a number another category has";
static const char POS_REASON_EXTRAS[] = "it now has POS settings a change from here would erase";
static const char POS_REASON_NAME_CUT[] = "its POS name is too long to send back; give a new name too";
static const char POS_REASON_MADE_A_NEW_ONE[] = "the POS made a new category instead of changing this one";
static const char POS_REASON_NO_ANSWER[] = "iCash didn't answer";
static const char POS_REASON_NOT_THERE[] = "iCash didn't answer twice; check iCash, then change it again";
static const char POS_REASON_CUT_LIST[] = "iCash's list came back incomplete; look in iCash first";

_Static_assert(sizeof POS_REASON_TAKEN <= POS_REASON_BYTES, "the reason of a taken number fits");
_Static_assert(sizeof POS_REASON_EXTRAS <= POS_REASON_BYTES, "the reason of a group with settings of its own fits");
_Static_assert(sizeof POS_REASON_NAME_CUT <= POS_REASON_BYTES, "the reason of a name that was cut fits");
_Static_assert(sizeof POS_REASON_MADE_A_NEW_ONE <= POS_REASON_BYTES, "the fixed refusal fits a reason");
_Static_assert(sizeof POS_REASON_NO_ANSWER <= POS_REASON_BYTES, "the reason of a held add fits");
_Static_assert(sizeof POS_REASON_NOT_THERE <= POS_REASON_BYTES, "the reason of a stopped add fits");
_Static_assert(sizeof POS_REASON_CUT_LIST <= POS_REASON_BYTES, "the reason of an unchecked add fits");

#endif

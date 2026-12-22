#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(sizeof(editorial_rule_zone_set) == 16, "a changed zone entry needs a changed pc_zone_setting");
_Static_assert(offsetof(editorial_rule_zone_set, reserved) == 12, "a field out of reserved needs pc_zone_setting too");
_Static_assert(offsetof(editorial_rule_zone_set, dst_end_hour_utc) == offsetof(posting_zone_setting, dst_end_hour_utc),
               "both hold the same fields in the same order");

posting_zone_setting pc_zone_setting(const editorial_rule_zone_set *zone) {
    posting_zone_setting setting = {0};
    if (zone != NULL) memcpy(&setting, zone, sizeof setting);
    return setting;
}

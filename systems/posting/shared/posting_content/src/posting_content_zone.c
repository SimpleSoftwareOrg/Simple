#include <stddef.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(sizeof(editorial_rule_zone_set) == 16, "a changed zone entry needs a changed pc_zone_setting");
_Static_assert(offsetof(editorial_rule_zone_set, reserved) == 12, "a field out of reserved needs pc_zone_setting too");

posting_zone_setting pc_zone_setting(const editorial_rule_zone_set *zone) {
    posting_zone_setting setting = {0};
    if (zone == NULL) {
        return setting;
    }
    setting.std_offset_s = zone->std_offset_s;
    setting.dst_offset_s = zone->dst_offset_s;
    setting.dst_start_month = zone->dst_start_month;
    setting.dst_start_hour_utc = zone->dst_start_hour_utc;
    setting.dst_end_month = zone->dst_end_month;
    setting.dst_end_hour_utc = zone->dst_end_hour_utc;
    setting.reserved[0] = zone->reserved[0];
    setting.reserved[1] = zone->reserved[1];
    setting.reserved[2] = zone->reserved[2];
    setting.reserved[3] = zone->reserved[3];
    return setting;
}

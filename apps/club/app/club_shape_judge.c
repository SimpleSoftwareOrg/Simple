#include <stddef.h>

#include "apps/club/app/club_shape.h"
#include "lib/base/core/str.h"

static char g_built[CLUB_SHAPE_BYTES];

club_shape_finding club_shape_judge(const ev_application *application, const char *lock, size_t bytes,
                                    club_shape_report *report) {
    size_t built = club_shape_write(application, g_built, sizeof g_built);
    return club_shape_compare((core_str_t){lock, bytes}, (core_str_t){g_built, built}, report);
}

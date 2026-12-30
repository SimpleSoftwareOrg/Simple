#include "apps/club/app/club_app.h"
#include "tools/postshadow/postshadow_house.h"

evreplay_config postshadow_house(void) {
    return (evreplay_config){.application = club_host.application,
                             .tables = club_host.tables,
                             .memory = club_host.memory.bytes,
                             .memory_bytes = club_host.memory.size,
                             .scratch = club_host.scratch,
                             .scratch_bytes = club_host.scratch_bytes,
                             .group_bytes = club_host.group_bytes,
                             .window_bytes = club_host.window_bytes};
}

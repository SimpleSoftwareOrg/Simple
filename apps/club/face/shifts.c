#include "apps/club/face/looks.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

static const face_argument shifts_mine_arguments[] = {
    {.name = "night", .kind = FACE_ARGUMENT_NIGHT},
    {.name = "days", .least = 1, .most = VIEW_SHIFTS_MINE_NIGHTS, .kind = FACE_ARGUMENT_NUMBER},
    {.name = "next", .least = 1, .most = 1, .kind = FACE_ARGUMENT_NUMBER},
};

const face_look club_look_shifts_mine = {
    .read = "shifts.mine",
    .thing = &view_shifts_mine_table,
    .arguments = shifts_mine_arguments,
    .argument_count = sizeof shifts_mine_arguments / sizeof *shifts_mine_arguments,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

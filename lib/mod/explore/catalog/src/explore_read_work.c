#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/src/explore_digest.h"

bool explore_target_sound(const explore_target *target) {
    if (!explore_digest_set(target->app_digest)) return false;
    if (target->app_first > target->version || target->screens_first > target->version) return false;
    return (target->screens_first != 0) == explore_digest_set(target->screens_digest);
}

bool explore_tally_sound(const explore_tally *tally) {
    return tally->dull_pieces <= tally->pieces && (tally->dull_pieces == tally->pieces) == (tally->fresh == 0);
}

static bool names_a_program(const explore_version_told *told, bool wanted) {
    if ((told->project != 0) != wanted || (told->kind != 0) != wanted) return false;
    return (told->name_bytes != 0) == wanted && explore_digest_set(told->app_digest) == wanted;
}

bool explore_version_told_sound(const explore_version_told *told) {
    bool of_screens = told->what == EXPLORE_TOLD_SCREENS;
    if (!names_a_program(told, !of_screens) || explore_digest_set(told->screens_digest) != of_screens) return false;
    return (told->source != 0) == (told->source_system != EXPLORE_SOURCE_NONE);
}

bool explore_paused_sound(const explore_paused *paused) {
    if ((paused->said != 0) != (paused->person != 0)) return false;
    if (paused->why == EXPLORE_PAUSE_PERSON && paused->said == 0) return false;
    if (paused->why == EXPLORE_PAUSE_SIMULATION && paused->said != 0) return false;
    return (paused->case_number != 0) == (paused->why == EXPLORE_PAUSE_SIMULATION);
}

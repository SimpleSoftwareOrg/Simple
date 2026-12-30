#include "lib/io/reqtime/row/timetap.h"

#include <string.h>

static const char OTHER[] = "other";

static const char *const KINDS[TIMETAP_KINDS] = {
    [TIMETAP_PRESS] = "press", [TIMETAP_GO] = "go", [TIMETAP_BACK] = "back", [TIMETAP_NEXT] = "next",
};

static const char *const ENDS[TIMETAP_ENDS] = {
    [TIMETAP_DRAWN] = "drawn", [TIMETAP_FAILED] = "failed", [TIMETAP_LEFT] = "left", [TIMETAP_HIDDEN] = "hidden",
};

timerow timetap_row(const timetap *tap) {
    timerow row;
    memcpy(&row, tap, sizeof row);
    row.layout = TIMEROW_LAYOUT_TAP;
    return row;
}

bool timetap_read(const unsigned char *bytes, timetap *tap) {
    timerow row;
    if (!timerow_whole(bytes, TIMEROW_LAYOUT_TAP, &row)) return false;
    if (row.kind == 0 || row.kind >= TIMETAP_KINDS || row.ended == 0 || row.ended >= TIMETAP_ENDS) return false;
    memcpy(tap, &row, sizeof *tap);
    return true;
}

const char *timetap_kind_name(uint8_t kind) {
    return kind < TIMETAP_KINDS && KINDS[kind] != NULL ? KINDS[kind] : OTHER;
}

const char *timetap_end_name(uint8_t ended) {
    return ended < TIMETAP_ENDS && ENDS[ended] != NULL ? ENDS[ended] : OTHER;
}

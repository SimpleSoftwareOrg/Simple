#include "tools/parity/seeds/typical_venue.h"
#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/cases/calendar/seed_bad_name.h"
#include "tools/parity/cases/calendar/seed_bad_series.h"
#include "tools/parity/cases/calendar/seed_conformance.h"
#include "tools/parity/cases/calendar/seed_nights.h"
#include "tools/parity/cases/calendar/seed_pages.h"
#include "tools/parity/cases/calendar/seed_series.h"
#include "tools/parity/cases/calendar/seed_upcoming.h"

static const struct {
    calcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {CALCASE_SEED_TYPICAL, parity_seed_typical_venue, &parity_seed_typical_venue_len},
    {CALCASE_SEED_NIGHTS, calcase_seed_nights, &calcase_seed_nights_len},
    {CALCASE_SEED_UPCOMING, calcase_seed_upcoming, &calcase_seed_upcoming_len},
    {CALCASE_SEED_SERIES, calcase_seed_series, &calcase_seed_series_len},
    {CALCASE_SEED_PAGES, calcase_seed_pages, &calcase_seed_pages_len},
    {CALCASE_SEED_BAD_NAME, calcase_seed_bad_name, &calcase_seed_bad_name_len},
    {CALCASE_SEED_BAD_SERIES, calcase_seed_bad_series, &calcase_seed_bad_series_len},
    {CALCASE_SEED_CONFORMANCE, calcase_seed_conformance, &calcase_seed_conformance_len},
};

bool calcase_seed_raw(calcase_seed seed, core_str_t *raw) {
    for (size_t index = 0; index < sizeof raws / sizeof raws[0]; index++) {
        if (raws[index].seed == seed) {
            *raw = (core_str_t){(const char *)raws[index].bytes, *raws[index].length};
            return true;
        }
    }
    return false;
}

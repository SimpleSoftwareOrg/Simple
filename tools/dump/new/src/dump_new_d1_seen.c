#include <stddef.h>

#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "tools/dump/new/dump_new.h"

static uint32_t bookings_of(const d1_seen_rows *seen) {
    return seen->booking_count < D1_SEEN_BOOKINGS ? seen->booking_count : D1_SEEN_BOOKINGS;
}

static bool never_put(const d1_seen_booking *row) {
    return row->digest == 0 && row->cancelled_utc == 0 && row->put_at_us == 0;
}

static uint32_t put_count(const d1_seen_rows *seen) {
    uint32_t put = 0;
    for (uint32_t index = 0; index < bookings_of(seen); index++) {
        if (!never_put(&seen->bookings[index])) put++;
    }
    return put;
}

static bool rest_initial(const d1_seen_rows *seen) {
    const void *raw = seen;
    const unsigned char *bytes = raw;
    for (size_t index = 0; index < offsetof(d1_seen_rows, booking_count); index++) {
        if (bytes[index] != 0) return false;
    }
    return put_count(seen) == 0 && seen->content_count == 0;
}

void dump_new_d1_seen(dump_new_writer *writer) {
    const d1_seen_rows *seen = dump_new_state_of(writer, "d1.seen", sizeof(d1_seen_rows));
    if (seen == NULL) return;
    dump_new_begin(writer, "d1_seen.counts");
    dump_new_unsigned(writer, "records", bookings_of(seen));
    dump_new_unsigned(writer, "put", put_count(seen));
    dump_new_unsigned(writer, "rest_initial", rest_initial(seen) ? 1u : 0u);
    dump_new_end(writer);
}

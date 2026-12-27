#include "apps/club/app/tests/club_trial_kit.h"

#include <stdio.h>
#include <string.h>

static const club_trial_event_spec trial_jan_events[CLUB_TRIAL_EVENTS] = {
    {1u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000001", "f1000000000000000000000000000001", "Copper Echoes",
     "2027-01-15T20:00:00+00:00", "2027-01-16T02:00:00+00:00", "2027-01-16T20:00:00+00:00", "2027-01-17T02:00:00+00:00",
     NULL, NULL, "concert"},
    {2u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000002", "f1000000000000000000000000000002", "Lantern Hum",
     "2027-01-16T20:00:00+00:00", "2027-01-17T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"},
    {3u, 5u, 1u, 0u, "f1000000-0000-0000-0000-000000000003", "f1000000000000000000000000000003", "Slate Rhythm",
     "2027-01-17T18:00:00+00:00", "2027-01-17T23:00:00+00:00", NULL, NULL, "slate-poster.jpg", NULL, "party"},
    {4u, 5u, 2u, 0u, "f1000000-0000-0000-0000-000000000004", "f1000000000000000000000000000004", "Cedar Pulse",
     "2027-01-17T20:00:00+00:00", "2027-01-18T02:00:00+00:00", NULL, NULL, "cedar-poster.jpg", "cedar-wide.jpg", "party"},
    {5u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000005", "f1000000000000000000000000000005", "Moss Signal",
     "2027-01-22T20:00:00+00:00", "2027-01-23T02:00:00+00:00", "2027-01-23T20:00:00+00:00", "2027-01-24T02:00:00+00:00",
     NULL, NULL, "concert"}};

static const club_trial_row_spec trial_jan_rows[CLUB_TRIAL_ROWS] = {
    {"telegram", "f1000000000000000000000000000001", "2027-01-11T10:00:00Z", "en", "Copper Echoes\nRoom North", "", 1799661600, true, {0}},
    {"telegram", "f1000000000000000000000000000002", "2027-01-12T10:00:00Z", "en", "Lantern Hum\nRoom East", "", 1799748000, true, {0}},
    {"instagram", "f1000000000000000000000000000003", "2027-01-13T10:00:00Z", "en", "Slate Rhythm\nRoom West", "poster", 1799834400, true, {0}},
    {"instagram", "f1000000000000000000000000000004", "2027-01-14T10:00:00Z", "en", "Cedar Pulse\nRoom South", "poster,wide", 1799920800, true, {0}},
    {"telegram", "f1000000000000000000000000000005", "2027-01-15T10:00:00Z", "en", "Moss Signal\nNext Week Room", "", 1800007200, true, {0}},
    {"telegram", "-", "2027-01-17T10:00:00Z", "en", "Weekly note from Paper Hall", "", 1800180000, true, {0}}};

static const club_trial_event_spec trial_mar_events[CLUB_TRIAL_EVENTS] = {
    {1u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000001", "f1000000000000000000000000000001", "Copper Echoes",
     "2027-03-26T20:00:00+00:00", "2027-03-27T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"},
    {2u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000002", "f1000000000000000000000000000002", "Lantern Hum",
     "2027-03-27T20:00:00+00:00", "2027-03-28T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"},
    {3u, 5u, 1u, 0u, "f1000000-0000-0000-0000-000000000003", "f1000000000000000000000000000003", "Slate Rhythm",
     "2027-03-28T18:00:00+00:00", "2027-03-28T23:00:00+00:00", NULL, NULL, "slate-poster.jpg", NULL, "party"},
    {4u, 5u, 2u, 0u, "f1000000-0000-0000-0000-000000000004", "f1000000000000000000000000000004", "Cedar Pulse",
     "2027-03-28T20:00:00+00:00", "2027-03-29T02:00:00+00:00", NULL, NULL, "cedar-poster.jpg", "cedar-wide.jpg", "party"},
    {5u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000005", "f1000000000000000000000000000005", "Moss Signal",
     "2027-04-02T20:00:00+00:00", "2027-04-03T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"}};

static const club_trial_row_spec trial_mar_rows[CLUB_TRIAL_ROWS] = {
    {"telegram", "f1000000000000000000000000000001", "2027-03-22T10:00:00Z", "en", "Copper Echoes\nRoom North", "", 1805709600, true, {0}},
    {"telegram", "f1000000000000000000000000000002", "2027-03-23T10:00:00Z", "en", "Lantern Hum\nRoom East", "", 1805796000, true, {0}},
    {"instagram", "f1000000000000000000000000000003", "2027-03-24T10:00:00Z", "en", "Slate Rhythm\nRoom West", "poster", 1805882400, true, {0}},
    {"instagram", "f1000000000000000000000000000004", "2027-03-25T10:00:00Z", "en", "Cedar Pulse\nRoom South", "poster,wide", 1805968800, true, {0}},
    {"telegram", "f1000000000000000000000000000005", "2027-03-26T10:00:00Z", "en", "Moss Signal\nNext Week Room", "", 1806055200, true, {0}},
    {"telegram", "-", "2027-03-28T10:00:00Z", "en", "Weekly note from Paper Hall", "", 1806228000, true, {0}}};

static const club_trial_event_spec trial_oct_events[CLUB_TRIAL_EVENTS] = {
    {1u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000001", "f1000000000000000000000000000001", "Copper Echoes",
     "2027-10-29T20:00:00+00:00", "2027-10-30T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"},
    {2u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000002", "f1000000000000000000000000000002", "Lantern Hum",
     "2027-10-30T20:00:00+00:00", "2027-10-31T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"},
    {3u, 5u, 1u, 0u, "f1000000-0000-0000-0000-000000000003", "f1000000000000000000000000000003", "Slate Rhythm",
     "2027-10-31T18:00:00+00:00", "2027-10-31T23:00:00+00:00", NULL, NULL, "slate-poster.jpg", NULL, "party"},
    {4u, 5u, 2u, 0u, "f1000000-0000-0000-0000-000000000004", "f1000000000000000000000000000004", "Cedar Pulse",
     "2027-10-31T20:00:00+00:00", "2027-11-01T02:00:00+00:00", NULL, NULL, "cedar-poster.jpg", "cedar-wide.jpg", "party"},
    {5u, 10u, 0u, 0u, "f1000000-0000-0000-0000-000000000005", "f1000000000000000000000000000005", "Moss Signal",
     "2027-11-05T20:00:00+00:00", "2027-11-06T02:00:00+00:00", NULL, NULL, NULL, NULL, "concert"}};

static const club_trial_row_spec trial_oct_rows[CLUB_TRIAL_ROWS] = {
    {"telegram", "f1000000000000000000000000000001", "2027-10-25T10:00:00Z", "en", "Copper Echoes\nRoom North", "", 1824458400, true, {0}},
    {"telegram", "f1000000000000000000000000000002", "2027-10-26T10:00:00Z", "en", "Lantern Hum\nRoom East", "", 1824544800, true, {0}},
    {"instagram", "f1000000000000000000000000000003", "2027-10-27T10:00:00Z", "en", "Slate Rhythm\nRoom West", "poster", 1824631200, true, {0}},
    {"instagram", "f1000000000000000000000000000004", "2027-10-28T10:00:00Z", "en", "Cedar Pulse\nRoom South", "poster,wide", 1824717600, true, {0}},
    {"telegram", "f1000000000000000000000000000005", "2027-10-29T10:00:00Z", "en", "Moss Signal\nNext Week Room", "", 1824804000, true, {0}},
    {"telegram", "-", "2027-10-31T10:00:00Z", "en", "Weekly note from Paper Hall", "", 1824976800, true, {0}}};

static const club_trial_week_def trial_jan_def = {
    "2027-01-11", "2027-01-04T10:00:00Z", 1799647200, trial_jan_events, trial_jan_rows,
    "trial-jan-week", "Weekly note from Paper Hall", "2027-01-17T10:00:00Z", 1800180000};
static const club_trial_week_def trial_mar_def = {
    "2027-03-22", "2027-03-15T10:00:00Z", 1805695200, trial_mar_events, trial_mar_rows,
    "trial-mar-week", "Weekly note from Paper Hall", "2027-03-28T10:00:00Z", 1806228000};
static const club_trial_week_def trial_oct_def = {
    "2027-10-25", "2027-10-18T10:00:00Z", 1824444000, trial_oct_events, trial_oct_rows,
    "trial-oct-week", "Weekly note from Paper Hall", "2027-10-31T10:00:00Z", 1824976800};

static const char *const trial_bad_texts[CLUB_TRIAL_ROWS] = {
    "Copper EchoeX\nRoom North",
    "Lantern HuX\nRoom East",
    "Slate RhythX\nRoom West",
    "Cedar PulsX\nRoom South",
    "Moss SignaX\nNext Week Room",
    "Weekly note from Paper HalX"};

static const char *const trial_hour_late_iso[CLUB_TRIAL_ROWS] = {
    "2027-01-11T11:00:00Z",
    "2027-01-12T11:00:00Z",
    "2027-01-13T11:00:00Z",
    "2027-01-14T11:00:00Z",
    "2027-01-15T11:00:00Z",
    "2027-01-17T11:00:00Z"};

static const club_trial_week_def *trial_export_week;
static club_trial_row_spec trial_export_rows[CLUB_TRIAL_ROW_MAX];
static uint32_t trial_export_count;
static bool trial_export_empty;
static char trial_export_esc[2048];

const club_trial_week_def *club_trial_jan_week(void) {
    return &trial_jan_def;
}

const club_trial_week_def *club_trial_mar_week(void) {
    return &trial_mar_def;
}

const club_trial_week_def *club_trial_oct_week(void) {
    return &trial_oct_def;
}

bool club_trial_escape_text(const char *src, char *dst, size_t cap) {
    size_t used = 0u;
    for (size_t pos = 0u; src[pos] != '\0'; pos++) {
        if (used + 3u > cap) {
            return false;
        }
        if (src[pos] == '\n') {
            dst[used] = '\\';
            dst[used + 1u] = 'n';
            used += 2u;
        } else {
            dst[used] = src[pos];
            used += 1u;
        }
    }
    dst[used] = '\0';
    return true;
}

void club_trial_export_reset(const club_trial_week_def *week) {
    trial_export_week = week;
    trial_export_empty = false;
    trial_export_count = CLUB_TRIAL_ROWS;
    for (uint32_t idx = 0u; idx < CLUB_TRIAL_ROWS; idx++) {
        trial_export_rows[idx] = week->rows[idx];
    }
}

void club_trial_export_set_time(uint32_t row_index, const char *iso_utc) {
    if (row_index < trial_export_count) {
        trial_export_rows[row_index].pub_iso = iso_utc;
    }
}

void club_trial_export_set_images(uint32_t row_index, const char *images) {
    if (row_index < trial_export_count) {
        trial_export_rows[row_index].images = images;
    }
}

static void trial_append_unknown_row(void) {
    if (trial_export_count < CLUB_TRIAL_ROW_MAX) {
        trial_export_rows[trial_export_count] = (club_trial_row_spec){
            "telegram", "f9000000000000000000000000000099", trial_export_week->rows[0].pub_iso,
            "en", "Ghost Note", "", trial_export_week->rows[0].due_utc, true, {0}};
        trial_export_count += 1u;
    }
}

void club_trial_export_mutate_on(uint32_t fault_kind, uint32_t row_index) {
    if (row_index >= trial_export_count) {
        return;
    }
    if (fault_kind == CLUB_TRIAL_FAULT_TEXT) {
        trial_export_rows[row_index].text = trial_bad_texts[row_index];
    } else if (fault_kind == CLUB_TRIAL_FAULT_PIC_MISSING) {
        trial_export_rows[row_index].images = "";
    } else if (fault_kind == CLUB_TRIAL_FAULT_PIC_ORDER) {
        trial_export_rows[row_index].images = "wide,poster";
    } else if (fault_kind == CLUB_TRIAL_FAULT_HOUR_LATE) {
        trial_export_rows[row_index].pub_iso = trial_hour_late_iso[row_index];
    } else if (fault_kind == CLUB_TRIAL_FAULT_TOL_EXACT) {
        trial_export_rows[row_index].pub_iso = "2027-01-12T10:15:00Z";
    } else if (fault_kind == CLUB_TRIAL_FAULT_TOL_OVER) {
        trial_export_rows[row_index].pub_iso = "2027-01-15T10:15:01Z";
    }
}

static void trial_shift_all_to_prev(void) {
    for (uint32_t idx = 0u; idx < trial_export_count; idx++) {
        trial_export_rows[idx].pub_iso = trial_export_week->prev_iso;
    }
}

static void trial_mutate_struct(uint32_t fault_kind) {
    if (fault_kind == CLUB_TRIAL_FAULT_WEEKLY_MISSING) {
        trial_export_rows[CLUB_TRIAL_WEEKLY_ROW].present = false;
    } else if (fault_kind == CLUB_TRIAL_FAULT_UNKNOWN) {
        trial_append_unknown_row();
    } else if (fault_kind == CLUB_TRIAL_FAULT_DUP && trial_export_count < CLUB_TRIAL_ROW_MAX) {
        trial_export_rows[trial_export_count] = trial_export_rows[0];
        trial_export_count += 1u;
    } else if (fault_kind == CLUB_TRIAL_FAULT_EMPTY) {
        trial_export_empty = true;
    } else if (fault_kind == CLUB_TRIAL_FAULT_WEEK_BEFORE) {
        trial_shift_all_to_prev();
    }
}

static void trial_mutate_field(uint32_t fault_kind) {
    static const uint32_t default_rows[7] = {0u, 0u, 2u, 3u, 1u, 1u, 4u};
    if (fault_kind >= CLUB_TRIAL_FAULT_TEXT && fault_kind <= CLUB_TRIAL_FAULT_TOL_OVER) {
        club_trial_export_mutate_on(fault_kind, default_rows[fault_kind]);
    }
}

void club_trial_export_mutate(uint32_t fault_kind) {
    if (fault_kind <= CLUB_TRIAL_FAULT_TOL_OVER) {
        trial_mutate_field(fault_kind);
    } else {
        trial_mutate_struct(fault_kind);
    }
}

static bool trial_render_one(const club_trial_row_spec *row, char *out_buf, size_t out_cap, size_t *used) {
    int wrote;
    if (!row->present || !club_trial_escape_text(row->text, trial_export_esc, sizeof trial_export_esc)) {
        return true;
    }
    wrote = snprintf(out_buf + *used, out_cap - *used, "%s\t%s\t%s\t%s\t%s\t%s\n",
                     row->export_channel, row->event_hex, row->pub_iso, row->lang, trial_export_esc, row->images);
    if (wrote <= 0 || (size_t)wrote >= out_cap - *used) {
        return false;
    }
    *used += (size_t)wrote;
    return true;
}

size_t club_trial_export_render(char *out_buf, size_t out_cap) {
    size_t used = 0u;
    if (trial_export_empty) {
        out_buf[0] = '\0';
        return 0u;
    }
    for (uint32_t idx = 0u; idx < trial_export_count; idx++) {
        if (!trial_render_one(&trial_export_rows[idx], out_buf, out_cap, &used)) {
            return 0u;
        }
    }
    return used;
}

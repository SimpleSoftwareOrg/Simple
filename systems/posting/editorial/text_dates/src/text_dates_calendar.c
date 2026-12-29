#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    TEXT_DATES_LEAP_YEAR = 2000,
    TEXT_DATES_LEAP_MONTH = 2,
    TEXT_DATES_LEAP_DAY = 29,
    TEXT_DATES_LEAP_YEARS_APART_MOST = 8
};

typedef struct text_dates_near {
    int32_t near_day;
    int32_t best_day;
    int32_t best_dist;
    uint32_t month;
    uint32_t day;
    uint8_t reserved[4];
} text_dates_near;

int32_t text_dates_clamp_near(int32_t near_day) {
    int32_t clamped = near_day;
    if (clamped < 0) {
        clamped = 0;
    }
    if (clamped > POSTING_ZONE_LAST_DAY) {
        clamped = POSTING_ZONE_LAST_DAY;
    }
    return clamped;
}

int32_t text_dates_near_year(int32_t near_day) {
    int32_t clamped = text_dates_clamp_near(near_day);
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(clamped, &year, &month, &day);
    return year;
}

static bool text_dates_day_fits(int32_t year, uint32_t month, uint32_t day) {
    if (year < TEXT_DATES_YEAR_MIN || year > TEXT_DATES_YEAR_MAX) {
        return false;
    }
    if (month < 1u || month > TEXT_DATES_MONTH_MAX) {
        return false;
    }
    return day <= (uint32_t)posting_zone_month_days(year, text_dates_u8(month));
}

static bool text_dates_near_better(int32_t cand, int32_t dist, int32_t best, int32_t best_dist) {
    return dist < best_dist || (dist == best_dist && cand > best);
}

static void text_dates_near_try(int32_t year, text_dates_near *near) {
    if (near->month < 1u || near->month > TEXT_DATES_MONTH_MAX || near->day < 1u || near->day > TEXT_DATES_DAY_MAX) {
        return;
    }
    if (!text_dates_day_fits(year, near->month, near->day)) {
        return;
    }
    uint8_t month = text_dates_u8(near->month);
    uint8_t day = text_dates_u8(near->day);
    int32_t cand = posting_zone_day_from_civil(year, month, day);
    int32_t dist = cand - near->near_day;
    if (dist < 0) {
        dist = -dist;
    }
    if (!text_dates_near_better(cand, dist, near->best_day, near->best_dist)) {
        return;
    }
    near->best_day = cand;
    near->best_dist = dist;
}

int32_t text_dates_nearest(text_dates_ctx *ctx, uint32_t month, uint32_t day) {
    if (!text_dates_day_fits(TEXT_DATES_LEAP_YEAR, month, day)) {
        return -1;
    }
    text_dates_near near = {
        .near_day = ctx->near_day,
        .best_day = -1,
        .best_dist = INT32_MAX,
        .month = month,
        .day = day,
    };
    int32_t span = (month == TEXT_DATES_LEAP_MONTH && day == TEXT_DATES_LEAP_DAY) ? TEXT_DATES_LEAP_YEARS_APART_MOST : 1;
    for (int32_t delta = -span; delta <= span; delta++) {
        text_dates_near_try(ctx->near_year + delta, &near);
    }
    return near.best_day;
}

int32_t text_dates_piece_day(text_dates_ctx *ctx, const text_dates_piece *piece) {
    if (piece->month < 1u || piece->month > TEXT_DATES_MONTH_MAX ||
        piece->day < 1u || piece->day > TEXT_DATES_DAY_MAX) {
        return -1;
    }
    if (piece->has_year != 0u) {
        if (piece->year < (uint32_t)TEXT_DATES_YEAR_MIN || piece->year > (uint32_t)TEXT_DATES_YEAR_MAX) {
            return -1;
        }
        if (piece->day > (uint32_t)posting_zone_month_days((int32_t)piece->year, text_dates_u8(piece->month))) {
            return -1;
        }
        return posting_zone_day_from_civil((int32_t)piece->year, text_dates_u8(piece->month),
                                           text_dates_u8(piece->day));
    }
    return text_dates_nearest(ctx, piece->month, piece->day);
}

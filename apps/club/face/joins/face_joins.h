#ifndef APPS_CLUB_FACE_FACE_JOINS_H
#define APPS_CLUB_FACE_FACE_JOINS_H

#include "apps/club/face/mine/mine.h"
#include "apps/club/face/month/month.h"
#include "apps/club/face/night/night.h"
#include "apps/club/face/reading/reading.h"
#include "apps/club/face/waits/waits.h"
#include "lib/view/rows/rows.h"

void face_join_tonight(rows *builder, const void *subject);
void face_join_my_shifts(rows *builder, const void *subject);
void face_join_night_plan(rows *builder, const void *subject);
void face_join_month(rows *builder, const void *subject);
void face_join_reading(rows *builder, const void *subject);
void face_join_waits(rows *builder, const void *subject);
void face_join_next_shift(rows *builder, const void *subject);

#endif

#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_KNOWHOW_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_KNOWHOW_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum {
    INVENTED_ART_CLOSING = 101u,
    INVENTED_ART_BARREL = 102u,
    INVENTED_ART_OWNERS = 103u,
    INVENTED_ART_ARCHIVED = 104u,
    INVENTED_ART_LONG = 105u,
    INVENTED_ART_FULL_FIRST = 101u,
    INVENTED_KNOWHOW_FULL_COUNT = 41u,
    INVENTED_KNOWHOW_CAT_BAR = 1u,
    INVENTED_KNOWHOW_CAT_GUIDE = 2u,
    INVENTED_KNOWHOW_AUTHOR = 1u,
    INVENTED_KNOWHOW_READER_NEW = 2u,
    INVENTED_KNOWHOW_READER_OLD = 4u,
    INVENTED_KNOWHOW_FRESH_GAP_DAYS = 10,
    INVENTED_KNOWHOW_STALE_GAP_DAYS = 200
};

typedef struct invented_knowhow_stores {
    knowhow_book *book;
    knowhow_text *text;
    knowhow_receipts *receipts;
} invented_knowhow_stores;

extern const invented_family invented_family_knowhow;

__attribute__((warn_unused_result)) bool invented_knowhow_fill(invented_words words, invented_knowhow_stores *stores);
__attribute__((warn_unused_result)) bool invented_knowhow_put_plain(invented_knowhow_stores *stores, uint32_t article, const char *title, const char *body);

#endif

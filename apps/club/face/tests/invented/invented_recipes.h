#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_RECIPES_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_RECIPES_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"

enum {
    INVENTED_RECIPES_CAT_STOCK_SPIRITS = 60u,
    INVENTED_RECIPES_CAT_STOCK_MIXERS = 61u,
    INVENTED_RECIPES_FULL_COUNT = 41u,
    INVENTED_STOCK_GIN = 501u,
    INVENTED_STOCK_TONIC = 502u,
    INVENTED_STOCK_SYRUP = 503u,
    INVENTED_STOCK_KEG = 504u,
    INVENTED_STOCK_GARNISH = 505u,
    INVENTED_STOCK_REMOVED = 506u,
    INVENTED_STOCK_EXTRA_ONE = 507u,
    INVENTED_STOCK_EXTRA_TWO = 508u
};

extern const invented_family invented_family_recipes;

__attribute__((warn_unused_result)) bool invented_recipes_fill(invented_words words, recipes_book *book);

#endif

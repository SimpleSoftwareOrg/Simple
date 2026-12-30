#ifndef SYSTEMS_POSTING_SHARED_POSTING_PICTURES_TESTS_POSTING_PICTURES_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_PICTURES_TESTS_POSTING_PICTURES_KIT_H

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { PICTURES_KIT_LIST_BYTES = 24 + 17 * 296, PICTURES_KIT_CASES = 34 };

typedef struct pictures_kit_list {
    _Alignas(8) unsigned char bytes[PICTURES_KIT_LIST_BYTES];
    uint32_t len;
} pictures_kit_list;

typedef struct pictures_kit_case {
    const char *name;
    size_t offset;
    uint8_t value;
    uint8_t rows;
    uint8_t count;
    uint8_t post_why;
    bool event_ok;
} pictures_kit_case;

extern const pictures_kit_case PICTURES_KIT_TABLE[PICTURES_KIT_CASES];

void pictures_kit_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t number, bool has_event);
void pictures_kit_start(pictures_kit_list *list, const uint8_t event_id[EDITORIAL_ID_BYTES]);
void pictures_kit_add(pictures_kit_list *list, const char *name, const char *address);
void pictures_kit_one(pictures_kit_list *list, uint32_t number, const char *address);
void pictures_kit_case_list(const pictures_kit_case *item, bool has_event, pictures_kit_list *list);
__attribute__((warn_unused_result)) posting_pictures_change pictures_kit_change(const pictures_kit_list *list);

#endif

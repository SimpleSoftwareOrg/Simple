#ifndef LIB_VIEW_MOCKUP_MOCKUP_PLACES_H
#define LIB_VIEW_MOCKUP_MOCKUP_PLACES_H

#include <stdint.h>

typedef enum { MOCKUP_PART = 1, MOCKUP_PARTS, MOCKUP_ACTION, MOCKUP_BOUND, MOCKUP_PLAIN } mockup_kind;

typedef enum { MOCKUP_COMPUTES = 1, MOCKUP_OPENS, MOCKUP_ASKS } mockup_effect;

typedef struct mockup_place {
    const char *name;
    mockup_kind kind;
    uint8_t reserved[4];
} mockup_place;

typedef struct mockup_component {
    const char *name;
    uint32_t catalog;
    uint32_t first;
    uint32_t count;
    uint8_t reserved[4];
} mockup_component;

typedef struct mockup_function {
    const char *name;
    uint32_t catalog;
    mockup_effect effect;
} mockup_function;

extern const char *const mockup_catalogs[];
extern const uint32_t mockup_catalog_count;
extern const mockup_place mockup_places[];
extern const uint32_t mockup_place_count;
extern const mockup_component mockup_components[];
extern const uint32_t mockup_component_count;
extern const mockup_function mockup_functions[];
extern const uint32_t mockup_function_count;

#endif

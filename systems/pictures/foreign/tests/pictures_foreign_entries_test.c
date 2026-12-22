#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/pictures/foreign/pictures_foreign.h"

typedef struct pictures_foreign_expect {
    const ev_entry *entry;
    const char *name;
    uint32_t kind;
    uint32_t number;
} pictures_foreign_expect;

static const pictures_foreign_expect foreign_wanted[] = {
    {&calendar_event_set_entry, "calendar.event_set", PICTURES_FOREIGN_CALENDAR_EVENT_SET, 61440},
    {&calendar_event_named_entry, "calendar.event_named", PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, 61441},
    {&calendar_event_slugged_entry, "calendar.event_slugged", PICTURES_FOREIGN_CALENDAR_EVENT_SLUGGED, 61442},
    {&calendar_event_removed_entry, "calendar.event_removed", PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED, 61443},
    {&calendar_event_content_set_entry, "calendar.event_content_set", PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET, 61444},
    {&calendar_event_images_set_entry, "calendar.event_images_set", PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET, 61445},
    {&calendar_event_series_set_entry, "calendar.event_series_set", PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET, 61446},
    {&calendar_series_set_entry, "calendar.series_set", PICTURES_FOREIGN_CALENDAR_SERIES_SET, 61447},
    {&calendar_series_removed_entry, "calendar.series_removed", PICTURES_FOREIGN_CALENDAR_SERIES_REMOVED, 61448},
    {&calendar_brand_set_entry, "calendar.brand_set", PICTURES_FOREIGN_CALENDAR_BRAND_SET, 61449},
    {&people_added_entry, "people.added", PICTURES_FOREIGN_PEOPLE_ADDED, 61450},
    {&people_named_entry, "people.named", PICTURES_FOREIGN_PEOPLE_NAMED, 61451},
    {&people_email_set_entry, "people.email_set", PICTURES_FOREIGN_PEOPLE_EMAIL_SET, 61452},
    {&people_removed_entry, "people.removed", PICTURES_FOREIGN_PEOPLE_REMOVED, 61453},
    {&people_owners_seeded_entry, "people.owners_seeded", PICTURES_FOREIGN_PEOPLE_OWNERS_SEEDED, 61454},
    {&editorial_posting_approver_set_entry, "editorial.posting_approver_set", PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, 61455},
    {&editorial_posting_editor_set_entry, "editorial.posting_editor_set", PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET, 61456},
};

enum { FOREIGN_WANTED = sizeof foreign_wanted / sizeof foreign_wanted[0] };

static void t_the_catalog_is_pictures_foreign_with_17_entries(ctest_t *test) {
    CHECK_EQ_STR(test, pictures_foreign.name, "pictures.foreign");
    CHECK_EQ_U64(test, pictures_foreign.scope, 15);
    CHECK_EQ_U64(test, pictures_foreign.entry_count, 17);
    CHECK_EQ_U64(test, pictures_foreign.library_count, 0);
    CHECK_EQ_U64(test, PICTURES_FOREIGN_COUNT, 17);
    CHECK_EQ_U64(test, FOREIGN_WANTED, 17);
}

static void t_every_kind_is_the_owners_entry_in_its_place(ctest_t *test) {
    for (uint16_t index = 0; index < FOREIGN_WANTED; index++) {
        const pictures_foreign_expect *want = &foreign_wanted[index];
        CHECK_EQ_U64(test, want->kind, want->number);
        CHECK(test, evcat_entry(&pictures_foreign, 61440 + index) == want->entry);
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_I64(test, want->entry->border, EV_EXTERNAL);
    }
    CHECK(test, evcat_entry(&pictures_foreign, 61457) == NULL);
}

CTEST_SUITE("pictures_foreign_entries",
            {"the_catalog_is_pictures_foreign_with_17_entries", t_the_catalog_is_pictures_foreign_with_17_entries},
            {"every_kind_is_the_owners_entry_in_its_place", t_every_kind_is_the_owners_entry_in_its_place})

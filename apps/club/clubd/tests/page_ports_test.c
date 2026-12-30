#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/system/posting_system.h"
#include "systems/venue/shared/venue_people/venue_people.h"

static const root_page_ports *const asked = &clubd_kit_sim.memory.pages.ports;

static void t_a_state_and_a_system_come_from_the_application_that_runs(ctest_t *test) {
    uint32_t bytes = 1;
    CHECK(test, store_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, asked->state(asked->context, CLUB_VENUE, "venue.people", &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, sizeof(venue_people_people));
    CHECK(test, asked->state(asked->context, CLUB_VENUE, "venue.nothing", &bytes) == NULL && bytes == 0);
    CHECK(test, asked->system(asked->context, CLUB_POSTING) == &posting_system);
    CHECK(test, asked->system(asked->context, CLUB_SYSTEMS) == NULL);
    CHECK(test, asked->store_serves(asked->context, core_str_from_cstr("TELEGRAM_BOT_TOKEN")));
    CHECK(test, !asked->store_serves(asked->context, core_str_from_cstr("NO_SUCH_KEY")));
    CHECK(test, asked->audience(asked->context).len > 0);
}

static void t_events_are_counted_and_a_wrong_event_is_not_taken(ctest_t *test) {
    const evhost_input wrong = {.system = CLUB_SYSTEMS, .kind = 1};
    CHECK(test, store_kit_club("PAGE_BLOCKS=on\n"));
    const uint64_t before = asked->events(asked->context, CLUB_VENUE);
    CHECK_EQ_U64(test, before, evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_VENUE));
    CHECK(test, !asked->push(asked->context, &wrong));
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"add\",\"name\":\"New Example\",\"email\":\"caller09@example.org\""));
    CHECK(test, asked->events(asked->context, CLUB_VENUE) > before);
}

CTEST_SUITE("page_ports", {"a_state_and_a_system_come_from_the_application_that_runs", t_a_state_and_a_system_come_from_the_application_that_runs},
            {"events_are_counted_and_a_wrong_event_is_not_taken", t_events_are_counted_and_a_wrong_event_is_not_taken})

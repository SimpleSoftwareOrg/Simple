#include "apps/club/clubd/tests/page_screens_kit.h"
#include "ctest/ctest.h"

static const char EVENT_PAGE[] =
    "{\"name\":\"night\",\"title\":\"Night\",\"address\":\"/night/{night}\",\"parent\":\"nights\",\"thing\":\"night\",\"need\":[\"basic\"],"
    "\"blocks\":[{\"block\":\"night_plan\"},{\"block\":\"night_result\"},{\"block\":\"night_income\"},{\"block\":\"night_set_income\"},"
    "{\"block\":\"night_set_cost\"},{\"block\":\"night_set_free\"}]}";
static const char EVENT_NIGHT[] = "/night/2027-01-16";

static const page_screens_look_case event_owner[] = {
    {EVENT_NIGHT, "page01", "Rent, goods and the other costs of the month are not taken off here.", "You do not have access"},
    {EVENT_NIGHT, "page01", "Bar, door and tips", "You do not have access"},
    {EVENT_NIGHT, "page01", "Save the income", "You do not have access"},
    {EVENT_NIGHT, "page01", "Save the cost", "You do not have access"},
    {EVENT_NIGHT, "page01", "Save the free entrances", "You do not have access"}};

static const page_screens_look_case event_staff[] = {
    {EVENT_NIGHT, "page02", "Velvet Saturday", "Rent, goods and the other costs of the month are not taken off here."},
    {EVENT_NIGHT, "page02", "Velvet Saturday", "Bar, door and tips"},
    {EVENT_NIGHT, "page02", "Velvet Saturday", "Save the income"},
    {EVENT_NIGHT, "page02", "Velvet Saturday", "Save the cost"},
    {EVENT_NIGHT, "page02", "Velvet Saturday", "Save the free entrances"},
    {EVENT_NIGHT, "page02", "Velvet Saturday", "You do not have access"}};

static void t_one_page_holds_a_whole_event_and_only_for_owners_its_money(ctest_t *test) {
    CHECK(test, page_screens_start() && page_screens_try("page", "night", EVENT_PAGE) && page_screens_keep(1));
    page_screens_all(test, event_owner, sizeof event_owner / sizeof event_owner[0]);
    page_screens_all(test, event_staff, sizeof event_staff / sizeof event_staff[0]);
}

CTEST_SUITE("page_event_whole", {"one_page_holds_a_whole_event_and_only_for_owners_its_money",
                                 t_one_page_holds_a_whole_event_and_only_for_owners_its_money})

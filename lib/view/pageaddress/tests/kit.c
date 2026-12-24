#include "lib/view/pageaddress/tests/kit.h"

#include <string.h>

enum {
    DAY = 1 << PAGEADDRESS_AFTER,
    READ = (1 << PAGEADDRESS_AFTER) | (1 << PAGEADDRESS_PART),
    CHANGE = (1 << PAGEADDRESS_FROM) | (1 << PAGEADDRESS_PICK) | (1 << PAGEADDRESS_TRY),
    FORMS = (1 << PAGEADDRESS_ON) | (1 << PAGEADDRESS_FROM),
    MORE = (1 << PAGEADDRESS_NIGHT) | (1 << PAGEADDRESS_MONTH) | (1 << PAGEADDRESS_SPAN) | (1 << PAGEADDRESS_ON) | (1 << PAGEADDRESS_PART)
};

const address_kit_form address_kit_forms[ADDRESS_KIT_FORMS] = {
    {{"/", "/", NULL, "A page", "a thing", 1, DAY}, "/"},
    {{"/nights", "/nights", "/", "A page", "a thing", 1, DAY}, "/nights"},
    {{"/nights/{month}", "/nights/{month}", "/nights", "A page", "a thing", 1, DAY}, "/nights/2026-12"},
    {{"/night/{night}", "/night/{night}", "/", "A page", "a thing", 1, DAY}, "/night/2026-12-26"},
    {{"/event/{id}", "/event/{id}", "/", "A page", "a thing", 1, DAY}, "/event/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/shifts", "/shifts", "/", "A page", "a thing", 1, DAY}, "/shifts"},
    {{"/notices", "/notices", "/", "A page", "a thing", 1, DAY}, "/notices"},
    {{"/systems", "/systems", "/", "A page", "a thing", 1, DAY}, "/systems"},
    {{"/wishes", "/wishes", "/", "A page", "a thing", 1, DAY}, "/wishes"},
    {{"/wishes/{number}", "/wishes/{number}", "/wishes", "A page", "a thing", 1, DAY}, "/wishes/7"},
    {{"/menu", "/menu", "/", "A page", "a thing", 1, DAY}, "/menu"},
    {{"/night/{night}/close", "/night/{night}/close", "/night/{night}", "A page", "a thing", 1, 0}, "/night/2026-12-26/close"},
    {{"/bar", "/bar", "/", "A page", "a thing", 1, READ}, "/bar"},
    {{"/bar/group/{till}", "/bar/group/{till}", "/bar", "A page", "a thing", 1, READ}, "/bar/group/new-3"},
    {{"/bar/{till}", "/bar/{till}", "/bar", "A page", "a thing", 1, READ}, "/bar/1042"},
    {{"/bar/stock", "/bar/stock", "/bar", "A page", "a thing", 1, READ}, "/bar/stock"},
    {{"/bar/stock/{eik}", "/bar/stock/{eik}", "/bar/stock", "A page", "a thing", 1, READ}, "/bar/stock/123456789"},
    {{"/bar/stock/{eik}/{place}", "/bar/stock/{eik}/{place}", "/bar/stock/{eik}", "A page", "a thing", 1, READ}, "/bar/stock/1234567890123/0"},
    {{"/knowhow", "/knowhow", "/", "A page", "a thing", 1, READ}, "/knowhow"},
    {{"/knowhow/{number}", "/knowhow/{number}", "/knowhow", "A page", "a thing", 1, READ}, "/knowhow/12"},
    {{"/posts", "/posts", "/", "A page", "a thing", 1, READ}, "/posts"},
    {{"/posts/{id}", "/posts/{id}", "/posts", "A page", "a thing", 1, READ}, "/posts/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/posts/by-hand/{id}", "/posts/by-hand/{id}", "/posts", "A page", "a thing", 1, READ}, "/posts/by-hand/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/posts/setup", "/posts/setup", "/posts", "A page", "a thing", 1, READ}, "/posts/setup"},
    {{"/office", "/office", "/", "A page", "a thing", 1, DAY}, "/office"},
    {{"/office/{name}", "/office/{name}", "/office", "A page", "a thing", 1, DAY}, "/office/cash"},
    {{"/office/{name}/{number}", "/office/{name}/{number}", "/office/{name}", "A page", "a thing", 1, DAY}, "/office/cash/9"},
    {{"/team", "/team", "/", "A page", "a thing", 1, DAY}, "/team"},
    {{"/team/{number}", "/team/{number}", "/team", "A page", "a thing", 1, DAY}, "/team/4"},
    {{"/team/plan", "/team/plan", "/team", "A page", "a thing", 1, DAY}, "/team/plan"},
    {{"/team/rights", "/team/rights", "/team", "A page", "a thing", 1, DAY}, "/team/rights"},
    {{"/team/rights/{number}", "/team/rights/{number}", "/team/rights", "A page", "a thing", 1, DAY}, "/team/rights/4"},
    {{"/guests", "/guests", "/", "A page", "a thing", 1, DAY}, "/guests"},
    {{"/guests/booking/{id}", "/guests/booking/{id}", "/guests", "A page", "a thing", 1, DAY}, "/guests/booking/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/guests/cases", "/guests/cases", "/guests", "A page", "a thing", 1, DAY}, "/guests/cases"},
    {{"/guests/cases/{number}", "/guests/cases/{number}", "/guests/cases", "A page", "a thing", 1, DAY}, "/guests/cases/3"},
    {{"/guests/cases/{number}/entries", "/guests/cases/{number}/entries", "/guests/cases/{number}", "A page", "a thing", 1, DAY}, "/guests/cases/3/entries"},
    {{"/guests/cases/people", "/guests/cases/people", "/guests/cases", "A page", "a thing", 1, DAY}, "/guests/cases/people"},
    {{"/guests/cases/people/{number}", "/guests/cases/people/{number}", "/guests/cases/people", "A page", "a thing", 1, DAY}, "/guests/cases/people/5"},
    {{"/guests/cases/opened", "/guests/cases/opened", "/guests/cases", "A page", "a thing", 1, DAY}, "/guests/cases/opened"},
    {{"/guests/inbox", "/guests/inbox", "/guests", "A page", "a thing", 1, DAY}, "/guests/inbox"},
    {{"/guests/inbox/{id}", "/guests/inbox/{id}", "/guests/inbox", "A page", "a thing", 1, DAY}, "/guests/inbox/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/guests/inbox/opened", "/guests/inbox/opened", "/guests/inbox", "A page", "a thing", 1, DAY}, "/guests/inbox/opened"},
    {{"/inbox/settings", "/inbox/settings", "/", "A page", "a thing", 1, DAY}, "/inbox/settings"},
    {{"/my/{own}", "/my/{own}", "/", "A page", "a thing", 1, DAY}, "/my/friday"},
    {{"/club/{own}", "/club/{own}", "/", "A page", "a thing", 1, DAY}, "/club/bar_2"},
    {{"/change/{name}", "/change/{name}", "/", "A page", "a thing", 1, CHANGE}, "/change/night"},
    {{"/change/{name}/add", "/change/{name}/add", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/night/add"},
    {{"/change/{name}/add/{name}", "/change/{name}/add/{name}", "/change/{name}/add", "A page", "a thing", 1, CHANGE}, "/change/night/add/bar"},
    {{"/change/{name}/set/{name}", "/change/{name}/set/{name}", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/night/set/restock_2"},
    {{"/change/{name}/standard", "/change/{name}/standard", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/night/standard"},
    {{"/change/{name}/all", "/change/{name}/all", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/night/all"},
    {{"/change/{name}/title", "/change/{name}/title", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/my_1/title"},
    {{"/change/{name}/drop", "/change/{name}/drop", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/my_1/drop"},
    {{"/change/{name}/list", "/change/{name}/list", "/change/{name}", "A page", "a thing", 1, CHANGE}, "/change/night/list"},
    {{"/change/{name}/list/{number}", "/change/{name}/list/{number}", "/change/{name}/list", "A page", "a thing", 1, CHANGE}, "/change/night/list/3"},
    {{"/change/new", "/change/new", "/", "A page", "a thing", 1, CHANGE}, "/change/new"},
    {{"/change/first", "/change/first", "/", "A page", "a thing", 1, CHANGE}, "/change/first"},
    {{"/do/{name}/{name}", "/do/{name}/{name}", "/", "A page", "a thing", 1, FORMS}, "/do/cash/void"},
    {{"/ask/{form}", "/ask/{form}", "/", "A page", "a thing", 1, FORMS}, "/ask/0123456789abcdef0123456789abcdef"},
    {{"/pick/{form}/{field}", "/pick/{form}/{field}", "/", "A page", "a thing", 1, DAY}, "/pick/0123456789abcdef0123456789abcdef/supplier.2"},
    {{"/more", "/more", "/", "A page", "a thing", 1, MORE}, "/more"},
    {{"/more/{name}", "/more/{name}", "/more", "A page", "a thing", 1, MORE}, "/more/calendar"},
    {{"/more/{name}/{name}", "/more/{name}/{name}", "/more/{name}", "A page", "a thing", 1, MORE}, "/more/calendar/night"},
};

static pageaddress_row address_kit_rows[ADDRESS_KIT_FORMS];

const pageaddress_row *address_kit_table(void) {
    for (uint16_t index = 0; index < ADDRESS_KIT_FORMS; index++) address_kit_rows[index] = address_kit_forms[index].row;
    return address_kit_rows;
}

bool address_kit_reads(const char *text, pageaddress *address) {
    return pageaddress_read(address_kit_table(), ADDRESS_KIT_FORMS, core_str_from_cstr(text), address);
}

const char *address_kit_row_of(const char *text) {
    pageaddress address;
    return address_kit_reads(text, &address) ? address.row->pattern : "";
}

bool address_kit_round_trip(const char *text) {
    pageaddress address;
    static char place[ADDRESS_KIT_TEXT_BYTES];
    core_buf_t written;
    if (!address_kit_reads(text, &address) || !core_buf_init(&written, place, sizeof place)) return false;
    if (!pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written)) return false;
    return strcmp(core_buf_cstr(&written), text) == 0;
}

bool address_kit_value_is(core_str_t value, const char *wanted) {
    return core_str_eq(value, core_str_from_cstr(wanted));
}

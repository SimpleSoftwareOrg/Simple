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
    {{"/loans", "/loans", "/", "A page", "a thing", 1, DAY}, "/loans"},
    {{"/loans/{month}", "/loans/{month}", "/loans", "A page", "a thing", 1, DAY}, "/loans/2026-12"},
    {{"/loan/{night}", "/loan/{night}", "/", "A page", "a thing", 1, DAY}, "/loan/2026-12-26"},
    {{"/exhibit/{id}", "/exhibit/{id}", "/", "A page", "a thing", 1, DAY}, "/exhibit/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/duties", "/duties", "/", "A page", "a thing", 1, DAY}, "/duties"},
    {{"/bulletins", "/bulletins", "/", "A page", "a thing", 1, DAY}, "/bulletins"},
    {{"/engines", "/engines", "/", "A page", "a thing", 1, DAY}, "/engines"},
    {{"/requests", "/requests", "/", "A page", "a thing", 1, DAY}, "/requests"},
    {{"/requests/{number}", "/requests/{number}", "/requests", "A page", "a thing", 1, DAY}, "/requests/7"},
    {{"/contents", "/contents", "/", "A page", "a thing", 1, DAY}, "/contents"},
    {{"/loan/{night}/seal", "/loan/{night}/seal", "/loan/{night}", "A page", "a thing", 1, 0}, "/loan/2026-12-26/seal"},
    {{"/cafe", "/cafe", "/", "A page", "a thing", 1, READ}, "/cafe"},
    {{"/cafe/shelf/{till}", "/cafe/shelf/{till}", "/cafe", "A page", "a thing", 1, READ}, "/cafe/shelf/new-3"},
    {{"/cafe/{till}", "/cafe/{till}", "/cafe", "A page", "a thing", 1, READ}, "/cafe/1042"},
    {{"/cafe/store", "/cafe/store", "/cafe", "A page", "a thing", 1, READ}, "/cafe/store"},
    {{"/cafe/store/{eik}", "/cafe/store/{eik}", "/cafe/store", "A page", "a thing", 1, READ}, "/cafe/store/123456789"},
    {{"/cafe/store/{eik}/{place}", "/cafe/store/{eik}/{place}", "/cafe/store/{eik}", "A page", "a thing", 1, READ}, "/cafe/store/1234567890123/0"},
    {{"/guide", "/guide", "/", "A page", "a thing", 1, READ}, "/guide"},
    {{"/guide/{number}", "/guide/{number}", "/guide", "A page", "a thing", 1, READ}, "/guide/12"},
    {{"/letters", "/letters", "/", "A page", "a thing", 1, READ}, "/letters"},
    {{"/letters/{id}", "/letters/{id}", "/letters", "A page", "a thing", 1, READ}, "/letters/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/letters/slow-post/{id}", "/letters/slow-post/{id}", "/letters", "A page", "a thing", 1, READ}, "/letters/slow-post/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/letters/setup", "/letters/setup", "/letters", "A page", "a thing", 1, READ}, "/letters/setup"},
    {{"/bureau", "/bureau", "/", "A page", "a thing", 1, DAY}, "/bureau"},
    {{"/bureau/{name}", "/bureau/{name}", "/bureau", "A page", "a thing", 1, DAY}, "/bureau/coins"},
    {{"/bureau/{name}/{number}", "/bureau/{name}/{number}", "/bureau/{name}", "A page", "a thing", 1, DAY}, "/bureau/coins/9"},
    {{"/crew", "/crew", "/", "A page", "a thing", 1, DAY}, "/crew"},
    {{"/crew/{number}", "/crew/{number}", "/crew", "A page", "a thing", 1, DAY}, "/crew/4"},
    {{"/crew/chart", "/crew/chart", "/crew", "A page", "a thing", 1, DAY}, "/crew/chart"},
    {{"/crew/keys", "/crew/keys", "/crew", "A page", "a thing", 1, DAY}, "/crew/keys"},
    {{"/crew/keys/{number}", "/crew/keys/{number}", "/crew/keys", "A page", "a thing", 1, DAY}, "/crew/keys/4"},
    {{"/readers", "/readers", "/", "A page", "a thing", 1, DAY}, "/readers"},
    {{"/readers/card/{id}", "/readers/card/{id}", "/readers", "A page", "a thing", 1, DAY}, "/readers/card/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/readers/files", "/readers/files", "/readers", "A page", "a thing", 1, DAY}, "/readers/files"},
    {{"/readers/files/{number}", "/readers/files/{number}", "/readers/files", "A page", "a thing", 1, DAY}, "/readers/files/3"},
    {{"/readers/files/{number}/pages", "/readers/files/{number}/pages", "/readers/files/{number}", "A page", "a thing", 1, DAY}, "/readers/files/3/pages"},
    {{"/readers/files/folk", "/readers/files/folk", "/readers/files", "A page", "a thing", 1, DAY}, "/readers/files/folk"},
    {{"/readers/files/folk/{number}", "/readers/files/folk/{number}", "/readers/files/folk", "A page", "a thing", 1, DAY}, "/readers/files/folk/5"},
    {{"/readers/files/seen", "/readers/files/seen", "/readers/files", "A page", "a thing", 1, DAY}, "/readers/files/seen"},
    {{"/readers/mail", "/readers/mail", "/readers", "A page", "a thing", 1, DAY}, "/readers/mail"},
    {{"/readers/mail/{id}", "/readers/mail/{id}", "/readers/mail", "A page", "a thing", 1, DAY}, "/readers/mail/0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"},
    {{"/readers/mail/seen", "/readers/mail/seen", "/readers/mail", "A page", "a thing", 1, DAY}, "/readers/mail/seen"},
    {{"/mail/options", "/mail/options", "/", "A page", "a thing", 1, DAY}, "/mail/options"},
    {{"/mine/{own}", "/mine/{own}", "/", "A page", "a thing", 1, DAY}, "/mine/friday"},
    {{"/ours/{own}", "/ours/{own}", "/", "A page", "a thing", 1, DAY}, "/ours/cafe_2"},
    {{"/edit/{name}", "/edit/{name}", "/", "A page", "a thing", 1, CHANGE}, "/edit/loan"},
    {{"/edit/{name}/put", "/edit/{name}/put", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/loan/put"},
    {{"/edit/{name}/put/{name}", "/edit/{name}/put/{name}", "/edit/{name}/put", "A page", "a thing", 1, CHANGE}, "/edit/loan/put/cafe"},
    {{"/edit/{name}/tune/{name}", "/edit/{name}/tune/{name}", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/loan/tune/restock_2"},
    {{"/edit/{name}/plain", "/edit/{name}/plain", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/loan/plain"},
    {{"/edit/{name}/every", "/edit/{name}/every", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/loan/every"},
    {{"/edit/{name}/caption", "/edit/{name}/caption", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/my_1/caption"},
    {{"/edit/{name}/discard", "/edit/{name}/discard", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/my_1/discard"},
    {{"/edit/{name}/catalogue", "/edit/{name}/catalogue", "/edit/{name}", "A page", "a thing", 1, CHANGE}, "/edit/loan/catalogue"},
    {{"/edit/{name}/catalogue/{number}", "/edit/{name}/catalogue/{number}", "/edit/{name}/catalogue", "A page", "a thing", 1, CHANGE}, "/edit/loan/catalogue/3"},
    {{"/edit/fresh", "/edit/fresh", "/", "A page", "a thing", 1, CHANGE}, "/edit/fresh"},
    {{"/edit/start", "/edit/start", "/", "A page", "a thing", 1, CHANGE}, "/edit/start"},
    {{"/act/{name}/{name}", "/act/{name}/{name}", "/", "A page", "a thing", 1, FORMS}, "/act/shelf/tidy"},
    {{"/question/{form}", "/question/{form}", "/", "A page", "a thing", 1, FORMS}, "/question/0123456789abcdef0123456789abcdef"},
    {{"/choose/{form}/{field}", "/choose/{form}/{field}", "/", "A page", "a thing", 1, DAY}, "/choose/0123456789abcdef0123456789abcdef/lender.2"},
    {{"/further", "/further", "/", "A page", "a thing", 1, MORE}, "/further"},
    {{"/further/{name}", "/further/{name}", "/further", "A page", "a thing", 1, MORE}, "/further/diagram"},
    {{"/further/{name}/{name}", "/further/{name}/{name}", "/further/{name}", "A page", "a thing", 1, MORE}, "/further/diagram/loan"},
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

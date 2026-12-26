#include "lib/view/doorpages/doorpages.h"

#include <string.h>

#include "lib/view/doorpages/act_html.h"
#include "lib/view/doorpages/add_html.h"
#include "lib/view/doorpages/door_css.h"
#include "lib/view/doorpages/door_js.h"
#include "lib/view/doorpages/invite_html.h"
#include "lib/view/doorpages/signin_html.h"
#include "lib/view/doorpages/waiting_html.h"

typedef struct doorpages_row {
    const char *address;
    const char *type;
    const unsigned char *bytes;
    const size_t *len;
    bool number_behind;
} doorpages_row;

const char doorpages_headers[] =
    "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'\r\n"
    "Content-Security-Policy: form-action 'none'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "Content-Security-Policy: require-trusted-types-for 'script'; trusted-types 'none'\r\n"
    "Permissions-Policy: publickey-credentials-get=(self), publickey-credentials-create=(self)\r\n"
    "Cache-Control: no-store\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n";

static const doorpages_row doorpages_rows[DOORPAGES_FILES] = {
    {"/door", "text/html; charset=utf-8", doorpages_signin_html, &doorpages_signin_html_len, false},
    {"/door/add", "text/html; charset=utf-8", doorpages_add_html, &doorpages_add_html_len, false},
    {"/door/act/", "text/html; charset=utf-8", doorpages_act_html, &doorpages_act_html_len, true},
    {"/door/waiting", "text/html; charset=utf-8", doorpages_waiting_html, &doorpages_waiting_html_len, false},
    {"/door/invite", "text/html; charset=utf-8", doorpages_invite_html, &doorpages_invite_html_len, false},
    {"/door/door.js", "text/javascript; charset=utf-8", doorpages_door_js, &doorpages_door_js_len, false},
    {"/door/door.css", "text/css; charset=utf-8", doorpages_door_css, &doorpages_door_css_len, false},
};

bool doorpages_at(uint32_t index, doorpages_file *file) {
    if (file == NULL) return false;
    memset(file, 0, sizeof *file);
    if (index >= DOORPAGES_FILES) return false;
    file->address = doorpages_rows[index].address;
    file->type = doorpages_rows[index].type;
    file->bytes = doorpages_rows[index].bytes;
    file->len = *doorpages_rows[index].len;
    file->number_behind = doorpages_rows[index].number_behind;
    return true;
}

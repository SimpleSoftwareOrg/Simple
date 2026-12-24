#include "lib/view/keytable/src/keytable_internal.h"

enum { CTRL_SHIFT = KEYTABLE_CTRL | KEYTABLE_SHIFT, CTRL_ALT = KEYTABLE_CTRL | KEYTABLE_ALT };

static const keytable_key kept[] = {
    {KEYTABLE_CTRL, 'W'},
    {CTRL_SHIFT, 'W'},
    {CTRL_ALT, 'W'},
    {KEYTABLE_CTRL, 'T'},
    {CTRL_SHIFT, 'T'},
    {KEYTABLE_CTRL, 'N'},
    {CTRL_SHIFT, 'N'},
    {CTRL_SHIFT, 'P'},
    {KEYTABLE_CTRL, 'Q'},
    {CTRL_SHIFT, 'Q'},
    {CTRL_SHIFT, 'F'},
    {KEYTABLE_CTRL, KEYTABLE_TAB},
    {CTRL_SHIFT, KEYTABLE_TAB},
    {KEYTABLE_CTRL, KEYTABLE_PAGE_UP},
    {KEYTABLE_CTRL, KEYTABLE_PAGE_DOWN},
    {KEYTABLE_CTRL, '{'},
    {KEYTABLE_CTRL, '}'},
    {CTRL_ALT, KEYTABLE_LEFT},
    {CTRL_ALT, KEYTABLE_RIGHT},
    {KEYTABLE_CTRL, KEYTABLE_F4},
    {KEYTABLE_ALT, KEYTABLE_F4},
    {0, KEYTABLE_F11},
    {0, KEYTABLE_TAB},
    {KEYTABLE_SHIFT, KEYTABLE_TAB},
};

bool keytable_is_kept(keytable_key key) {
    for (uint32_t index = 0; index < sizeof kept / sizeof kept[0]; index++) {
        if (keytable_same(kept[index], key)) return true;
    }
    return false;
}

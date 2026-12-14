#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_shape.h"

static char g_text[CLUB_SHAPE_BYTES];

int main(void) {
    size_t bytes = club_shape_write(&club_application, g_text, sizeof g_text);
    if (bytes == 0) return 1;
    return fwrite(g_text, 1, bytes, stdout) == bytes ? 0 : 1;
}

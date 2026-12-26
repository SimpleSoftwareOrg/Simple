#include "apps/demo/app/demo_app.h"
#include "tools/lake/names/lakenames_program.h"
#include "tools/lake/names/names_demo.h"

int main(void) {
    return lakenames_program(&demo_served_application, names_demo_places, NAMES_DEMO_PLACES);
}

#include "apps/demo/app/demo_app.h"
#include "tools/evnames/evnames_program.h"
#include "tools/lake/names/names_demo.h"

int main(void) {
    return evnames_program(&demo_served_application, names_demo_places, NAMES_DEMO_PLACES);
}

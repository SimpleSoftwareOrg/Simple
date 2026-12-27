#include "apps/factory/app/factory_app.h"
#include "tools/lake/names/lakenames_program.h"

int main(void) {
    return lakenames_program_plain(&factory_application, "apps/factory/app");
}

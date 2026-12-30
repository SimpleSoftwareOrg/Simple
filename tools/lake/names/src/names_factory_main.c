#include "apps/factory/app/factory_app.h"
#include "tools/evnames/evnames_program.h"

int main(void) {
    return evnames_program_plain(&factory_application, "apps/factory/app");
}

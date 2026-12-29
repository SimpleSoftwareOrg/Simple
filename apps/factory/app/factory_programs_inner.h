#ifndef APPS_FACTORY_APP_FACTORY_PROGRAMS_INNER_H
#define APPS_FACTORY_APP_FACTORY_PROGRAMS_INNER_H

#include "apps/factory/app/factory_programs.h"

__attribute__((warn_unused_result)) bool factory_box_row(const container_list *list, const char *name, procd_template *templates, procd_program *row);
__attribute__((warn_unused_result)) bool factory_step_row(const clone_rows_list *list, const char *name, procd_template *templates, procd_program *row);
__attribute__((warn_unused_result)) bool factory_beside_ok(const container_spec *beside);
__attribute__((warn_unused_result)) bool factory_more_rows(factory_programs *programs, const factory_programs_spec *spec);

#endif

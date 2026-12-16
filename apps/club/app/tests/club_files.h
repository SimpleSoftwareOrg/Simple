#ifndef APPS_CLUB_APP_TESTS_CLUB_FILES_H
#define APPS_CLUB_APP_TESTS_CLUB_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/mediaserve/tests/porter.h"
#include "systems/house/cases/cases_media/cases_media.h"

enum { CLUB_FILES_PHOTO_BYTES = 5000 };

typedef enum club_files_who { CLUB_FILES_OWNER = 0, CLUB_FILES_STAFF = 1, CLUB_FILES_STRANGER = 2 } club_files_who;

extern uint32_t club_files_case;

bool club_files_ready(void);
bool club_files_again(void);
bool club_files_switched_off(void);
bool club_files_switched_on(void);
bool club_files_settled(void);
bool club_files_turn(void);
bool club_files_tool(const char *name, const char *arguments);
bool club_files_case_tool(const char *action, const char *rest);
bool club_files_erase(void);
uint32_t club_files_exports_kept(void);
const cases_media_book *club_files_book(void);

porter_client *club_files_get(club_files_who who, uint32_t number);
porter_client *club_files_export(club_files_who who, uint32_t case_id);
porter_client *club_files_get_begun(club_files_who who, uint32_t number);
porter_client *club_files_open(club_files_who who, uint32_t case_id);
porter_client *club_files_part(club_files_who who, uint32_t upload);
porter_client *club_files_done(club_files_who who, uint32_t upload);
porter_client *club_files_done_begun(club_files_who who, uint32_t upload);
uint32_t club_files_stored(club_files_who who);
bool club_files_whole(const porter_client *client);

#endif

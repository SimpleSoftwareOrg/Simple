#ifndef APPS_CLUB_FACE_REACH_FACE_VIEWER_H
#define APPS_CLUB_FACE_REACH_FACE_VIEWER_H

#include <stdbool.h>

#include "lib/view/face/face.h"
#include "lib/view/screenblock/screenblock_drawn.h"

__attribute__((warn_unused_result)) bool face_viewer_reads(const face_look *look);
__attribute__((warn_unused_result)) bool face_viewer_gets_drawn(const screenblock_drawn *drawn);

#endif

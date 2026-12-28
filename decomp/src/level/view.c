#include "view.h"

View view;
void (*view_camera_moved)(bool room_starts);
u16 (*view_cell)(int x, int y);
void (*sprites_come)(int slot);

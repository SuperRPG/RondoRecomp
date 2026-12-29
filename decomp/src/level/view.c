#include "view.h"

View view, view_drawn;
void (*view_camera_moved)(bool room_starts);
u16 (*view_cell)(int x, int y);
void (*sprites_come)(int slot);
int port_sound = -1;

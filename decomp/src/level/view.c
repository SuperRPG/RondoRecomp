#include "view.h"

View view;
void (*view_camera_moved)(void);
u16 (*view_cell)(int x, int y);

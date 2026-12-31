/* What the resident code calls each frame in the program that has the opening, the title and the file menu: they are
 * in opening.c, opening_pictures.c and file_menu.c. (The other two of its entries are in konami_logo.c and
 * stage_select.c.) */
#include "../system/system.h"

/* The subtitles, the stage map and the shop for tactics are in a bank of their own. */
static void bank_in_second_part(void)
{
    set_window(5, EFFECTS_DATA);
}

void title_works(void)
{
    bank_in_second_part();
    /* 0 opening_starts, 1 opening_plays, 2 title_waits_for_run, 3 title_comes_back, 4 opening_is_over, 5 title_ends */
    call_at(nth(0x870E, game.phase));
}

void opening_objects_work(void)
{
    for (u8 x = 0; x < SLOTS; x++)
        if (obj.kind[x] != 0) opening_object_works(obj.kind[x], x);
}

/* The two flames beside the chosen line, and the four more that some page has. */
void file_menu_works(void)
{
    enum { FLAMES = 0x26, MORE_FLAMES = 0x3A, FLICKERS = 0x88 };
    enum { SCREEN_STARTS = 0, STAGE_MAP = 0x0C };
    u8 y = LEFTOVER(y);

    bank_in_second_part();
    if (game.phase != SCREEN_STARTS && game.phase != STAGE_MAP && obj.picture[FLAMES] != 0) {
        for (int x = FLAMES; x < FLAMES + 2; x++) obj.palette[x] = FLICKERS;
        for (int x = FLAMES; x < FLAMES + 2; x++) menu_flame_flickers(x);
        if (obj.picture[MORE_FLAMES] != 0) {
            for (int x = MORE_FLAMES; x < MORE_FLAMES + 4; x++) obj.palette[x] = FLICKERS;
            for (int x = MORE_FLAMES; x < MORE_FLAMES + 4; x++) menu_flame_flickers(x);
        }
    }
    call_at_y(nth(0x9230, game.phase), y);
}

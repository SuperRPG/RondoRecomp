/* On to the next stage: which one it is, by the way out the hero took, and everything it needs from the disc: the
 * hero, the stage's code and pictures, its samples; and the drive goes to where its music is.
 *
 * game.stage counts Stage n as 2n and the other way, Stage n', as 2n + 1. Bit 7 is the stage's second area, where
 * the boss is; bit 6 asks for that very stage (the file menu does) and not for what comes after it. */
#include "../system/disc.h"

enum { SECOND_AREA = 0x80, THIS_ONE = 0x40 };
enum { STAGE_0 = 0, STAGE_1 = 2, STAGE_2_OTHER = 5, STAGE_3_OTHER = 7, STAGE_5 = 0x0A, STAGE_5_OTHER,
       STAGE_6, STAGE_7 = 0x0E, DRACULA = 0x10 };
enum { ASKED_FOR, NEXT_STAGE, NEXT_AREA_OF_IT = 3 };         /* game.arrival */
enum { FIRST_OTHER_EXIT = 5 };                               /* game.exit: from here on they lead to Stage n' */
enum { TO_STAGE_3_OTHER = 0x0A };                            /* the room of Stage 2' from which one gets to Stage 3' */
enum { RICHTER_BEAT = 0x11, MARIA_BEAT = 0x16, BEAT_DRACULA = 1 };                 /* bytes of progress; a bit */

/* tables, by stage: first areas, and second ones */
enum { STAGE_DATA = 0x74B1, BOSS_DATA = 0x74C2, STAGE_SAMPLES = 0x7230, BOSS_SAMPLES = 0x7241, STAGE_MUSIC = 0x7115,
       BOSS_MUSIC = 0x7126 };
enum { NO_MUSIC = 0xFF };

void stage_goes_on(void)
{
    game.substep = 0;
    game.hero_is_down = 0;
    game.way_step = 0;
    game.part = 0;
    game.switches = 0;
    game.life_taken = 0;
    game.not_read_too = 0;
    game.stage_flag = 0;
    game.health_shown = 0;
    game.hearts_shown = 5;
    game.exit &= 0x7F;
    screen_start_over();
    sounds_stop_now();

    game.stage_asked = game.stage;
    if (game.stage & THIS_ONE) {
        game.stage &= ~THIS_ONE;
        game.arrival = ASKED_FOR;
        game.room = 0;
        stage_load();
        return;
    }
    if (game.stage & SECOND_AREA) {
        game.stage = (game.stage & 0x7F) + 2;
        game.arrival = NEXT_STAGE;
    } else {
        game.stage = (game.stage | SECOND_AREA) & 0xFE;
        if (game.exit >= FIRST_OTHER_EXIT) game.stage |= 1;
        game.arrival = NEXT_AREA_OF_IT;
    }
    game.exit = 0;

    /* some stages have no second area, or go on elsewhere */
    switch (game.stage) {
    case STAGE_1:                                            /* (after a second area of Stage 0: all begins anew) */
        game.stage = STAGE_0;
        data_load(DATA_MENUS);
        data_load(DATA_MENU_PICTURES);
        samples_load(SAMPLES_MENUS);
        return;
    case SECOND_AREA | STAGE_0:
        game.stage = STAGE_1;
        game.arrival = NEXT_STAGE;
        break;
    case SECOND_AREA | STAGE_2_OTHER:
        if (game.room != TO_STAGE_3_OTHER) break;
        game.stage = STAGE_3_OTHER;
        game.arrival = NEXT_STAGE;
        break;
    case STAGE_5_OTHER:                                      /* only for who has beaten Dracula before */
        if ((progress[RICHTER_BEAT] | progress[MARIA_BEAT]) & BEAT_DRACULA) break;
        game.stage = STAGE_5;
        game.stage_asked = THIS_ONE | STAGE_5;
        break;
    case SECOND_AREA | STAGE_5_OTHER:
        game.stage = STAGE_6;
        game.stage_asked = THIS_ONE | STAGE_6;
        game.arrival = NEXT_STAGE;
        break;
    case SECOND_AREA | STAGE_6:
        game.stage = STAGE_7;
        game.stage_asked = THIS_ONE | STAGE_7;
        game.arrival = NEXT_STAGE;
        break;
    }
    game.room = 0;
    stage_load();
}

void stage_load(void)
{
    enum { data_at = 0x0A };                                 /* tmp[]: where the number of the stage's data is */
    u8 stage = game.stage & 0x7F;
    bool second = game.stage & SECOND_AREA;
    SET16(tmp[data_at], (second ? BOSS_DATA : STAGE_DATA) + stage);
    game.flags = second ? 9 : game.stage == STAGE_0 ? 1 : 0;
    if (game.character != game.hero_loaded) {
        game.hero_loaded = game.character;
        data_load(game.character);
    }
    data_load(rd(PTR(tmp[data_at])) + game.character);
    data_load(rd(PTR(tmp[data_at])) + 2);
    if (second || stage == DRACULA || stage == STAGE_6) stage_data_from_video();
    samples_load(rd((second ? BOSS_SAMPLES : STAGE_SAMPLES) + stage) + game.character);
    u8 music = rd((second ? BOSS_MUSIC : STAGE_MUSIC) + stage);
    if (music == NO_MUSIC) return;
    game.tune = music;
    u16 track = disc_record(music, TRACK_BYTES, TRACKS);
    do {
        disc_track_start(track);
    } while (card_7(bios.bl) != 0);
}

/* The last KB of the pictures that have been loaded into video RAM isn't pictures but data of the area; it goes to
 * where the area's code looks for it. (The sprites' table comes in its place in video RAM.) */
void stage_data_from_video(void)
{
    enum { DATA_IN_VIDEO = 0x7E00, DATA_FOR_AREA = 0x9C00, BLOCKS = 8, BLOCK = 0x80 };
    set_bank(4, game.first_bank);
    vdc_select_read();
    chip_put(DATA_IN_VIDEO);
    vdc_select_data();
    SET16(bios.al, DATA_FOR_AREA);
    for (int n = 0; n < BLOCKS; n++) {
        for (int at = 0; at < BLOCK; at += 2) {
            wr(PTR(bios.al) + at, io_rd(0x0002));
            wr(PTR(bios.al) + at + 1, io_rd(0x0003));
        }
        SET16(bios.al, PTR(bios.al) + BLOCK);
    }
}

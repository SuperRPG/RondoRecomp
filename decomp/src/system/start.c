/* The start, and the interrupt the whole game runs in. After the start there is nothing left to do but wait: 60 times a
 * second, when a picture is finished, the video chip interrupts, and then everything moves by one frame. */
#include "system.h"

/* System Card calls that say what their numbers mean */
enum { OWN_VIDEO = 2, OWN_TIMER = 4, VIDEO_VECTOR = 1, TIMER_VECTOR = 2 };

/* The program starts here once it is loaded. */
void game_start(void)
{
    clear_ram(0x2000, 0xDB);               /* all of it but the System Card's own and the stack */
    clear_ram(0x22D0, 0x1D30);
    card_37(0, 0x20, 0x1E);                /* a picture of 32 by 30 squares */
    start_dots();
}

void start_dots(void)
{
    card_36(0);                            /* wide dots: 256 in a line */
    start_sprites();
}

void start_sprites(void)
{
    SET16(sprite_table_at[0], 0x1000);
    card_54();                             /* no sprites yet */
    start_loads();
}

void start_loads(void)
{
    game.mode = LOGO;
    set_window(4, SOUND);
    set_window(5, SOUND + 1);
    set_window(6, SOUND + 2);
    sounds_set_up();
    screen_set_up();
    vdc_select(CHIP_LINES);
    io_wr(0x0002, 0xE0);                   /* 224 lines */
    data_load(DATA_MENUS);
    data_load(DATA_MENU_PICTURES);
    samples_load(SAMPLES_MENUS);
    game.area = NO_AREA;
    card_31(VIDEO_VECTOR, 0x77, 0x41);
    start_timer();
}

void start_timer(void)
{
    card_31(TIMER_VECTOR, 0x97, 0x42);
    start_main_loop();
}

void start_main_loop(void)
{
    own_interrupts = OWN_VIDEO | OWN_TIMER;
    set_window(4, PROGRAM);
    game.other_banks = 0;
    for (;;) idle();
}

/* ---- the video chip's interrupt ---- */

/* The picture's first split, if it has one. */
static void ask_for_split(void)
{
    game.split = 0;
    chip_set(CHIP_SPLIT_LINE, game.raster_line_now + 0x40);
    game.vdc_control |= SPLIT_WANTED;
}

/* What the frame before has worked out goes to the picture. */
static u8 picture_set_up(void)
{
    io_wr(0x0400, rd(0x43CE + game.width) ^ 4);
    screen_set_width(game.width << 1);
    game.vdc_control &= ~SPLIT_WANTED;
    game.raster_now = game.raster;
    if (game.raster_now != 0) {
        game.raster_line_now = game.raster_line;
        ask_for_split();
        split_layers_show();
    }
    u8 control = game.vdc_control;
    if (game.dark_for != 0 && --game.dark_for != 0) control &= ~(SPRITES_ON | BACKGROUND_ON);
    control |= BLANK_WANTED;
    vdc_select_control();
    game.vdc_control_now = control;
    io_wr(0x0002, control);
    layers.shown_x_part[0] = layers.x_part[0];
    layers.shown_x[0] = layers.x[0];
    layers.shown_x_high[0] = layers.x_high[0];
    layers.shown_y_part[0] = layers.y_part[0];
    layers.shown_y[0] = layers.y[0];
    layers.shown_y_high[0] = layers.y_high[0];
    scroll_to_layer(0);
    return control;
}

/* A frame: the picture, colors and tiles, sound, pads, the game itself in whatever mode it is, and the sprites of the
 * next picture. */
static void frame_works(void)
{
    if (port_sound >= 0 && !(game.sound_busy & 0x80)) {
        play_sound(port_sound);
        port_sound = -1;
    }
    u8 y = picture_set_up();
    set_window(4, EFFECTS);
    set_window(5, EFFECTS_DATA);
    set_window(6, EFFECTS_PICTURES);
    y = call_regs(COLORS_WORK, (Regs){.y = y}).y;      /* (the mode gets register y, too) */
    tiles_work(&y);
    sounds_play_on();
    card_33();                             /* the pads */
    random_next(NULL);
    set_window(4, PROGRAM);
    mode_works(y);
    set_window(3, 0);
    set_window(4, SPRITES);
    set_window(5, EFFECTS_DATA);
    sprites_build();
    set_window(3, RESIDENT);
    vdc_select(CHIP_SPRITE_TABLE);
    io_wr(0x0003, 0x10);                   /* writing this has the chip fetch the table */
    game.busy = 0;
    game.sound_busy = 0;
    if (game.narrow != 0) screen_set_width(2);
}

/* The frame's work has taken longer than a picture: that one is shown again, and only the music goes on. */
static void picture_stays(void)
{
    game.vdc_control &= ~SPLIT_WANTED;
    if (game.raster_now != 0) ask_for_split();
    vdc_select_control();
    io_wr(0x0002, game.vdc_control_now | BLANK_WANTED);
    scroll_to_layer(0);
    sounds_play_on();
}

/* It keeps the registers, the windows and the chip's register for interrupt_ends. */
void video_interrupt(u8 x)
{
    push(LEFTOVER(a));
    push(x);
    push(LEFTOVER(y));
    push(bank_at(4));
    push(bank_at(5));
    push(bank_at(6));
    push(game.vdc_register);
    game.interrupts = io_rd(0x0000);
    if (game.interrupts & IT_IS_A_SPLIT) {
        call_at(nth(SPLITS, game.raster_now));
        return;
    }
    if (game.interrupts & IT_IS_THE_BLANK) {
        irq_on();                          /* the splits come while the frame's work goes on */
        game.screens++;
        if (game.busy == 0) {
            game.busy++;
            frame_works();
        } else {
            picture_stays();
        }
    }
    interrupt_ends();
}

void interrupt_ends(void)
{
    vdc_select(pull());
    set_bank(6, pull());
    set_bank(5, pull());
    set_bank(4, pull());
    pull();
    pull();
    pull();
    timer_interrupt();
}

/* Nobody starts the timer. */
void timer_interrupt(void)
{
}

/* Waits until the picture is finished and keeps the next ones dark: what follows changes all of it, and takes long. */
void wait_for_blank(void)
{
    game.interrupts = 0;
    while (!(game.interrupts & IT_IS_THE_BLANK)) idle();
    game.raster_now = 0;
    vdc_select_control();
    game.vdc_control_now = game.vdc_control & ~(SPRITES_ON | BACKGROUND_ON);
    io_wr(0x0002, game.vdc_control_now);
}

/* The table of jumps at $4000, the start of the resident code. The game's parts come from the disc one by one, and find
 * what they share here: each entry is a jump to the real routine, wherever that has ended up. In C everybody calls that one straight,
 * so nothing here is called by name; the entries are kept for what still goes by address. A few entries whose routine
 * has no other address are with what they belong to. */
#include "system.h"

/* ---- the screen ---- */

void entry_screen_clear(void)
{
    screen_clear();
}

void tiles_put_0(u8 number)
{
    tiles_put(number, 0);
}

void entry_tiles_put(u8 number, u8 slot)
{
    tiles_put(number, slot);
}

void colors_animate_0(u8 number)
{
    colors_animate(number, 0);
}

void entry_colors_animate(u8 number, u8 slot)
{
    colors_animate(number, slot);
}

void colors_fade_out_0(u8 number)
{
    colors_fade_out(number, 0);
}

void entry_colors_fade_out(u8 number, u8 slot)
{
    colors_fade_out(number, slot);
}

void colors_fade_in_0(u8 number)
{
    colors_fade_in(number, 0);
}

void entry_colors_fade_in(u8 number, u8 slot)
{
    colors_fade_in(number, slot);
}

void entry_vdc_select_write(void)
{
    vdc_select_write();
}

void entry_vdc_select_read(void)
{
    vdc_select_read();
}

void entry_vdc_select_data(void)
{
    vdc_select_data();
}

void entry_vdc_select_control(void)
{
    vdc_select_control();
}

void entry_vdc_step_1(void)
{
    vdc_step_1();
}

/* takes tmp[4] */
void entry_draw_picture(u8 number, u8 y)
{
    draw_picture(number, y);
}

/* ---- numbers ---- */

/* takes tmp[0-3] */
u8 entry_angle_of_way(void)
{
    return angle_of_way();
}

/* takes tmp[0], tmp[1] */
void entry_sine_times(u8 angle)
{
    sine_times(angle);
}

/* takes tmp[0], tmp[1] */
void entry_cosine_times(u8 angle)
{
    cosine_times(angle);
}

bool entry_random_next(bool *r_z)
{
    return random_next(r_z);
}

u8 entry_chance_from_objects(u8 x, bool c)
{
    return chance_from_objects(x, c);
}

u8 entry_bit_of_number(u8 number, u8 *r_y)
{
    return bit_of_number(number, r_y);
}

/* ---- objects ---- */

void entry_object_clear(u8 x)
{
    object_clear(x);
}

void object_clear_y(u8 y)
{
    object_clear(y);
}

void entry_object_make(u8 kind, u8 x, u8 y)
{
    object_make(kind, x, y);
}

bool entry_object_set_up(u8 x, u8 *r_y)
{
    return object_set_up(x, r_y);
}

void entry_mark_number_gone(u8 number)
{
    mark_number_gone(number);
}

bool entry_free_slot_from_20(u8 *r_y)
{
    return free_slot_from_20(r_y);
}

bool entry_free_slot_from_30(u8 *r_y, bool *r_z)
{
    return free_slot_from_30(r_y, r_z);
}

bool entry_free_slot_from_50(u8 *r_y)
{
    return free_slot_from_50(r_y);
}

void entry_copy_place(u8 x, u8 y)
{
    copy_place(x, y);
}

void entry_copy_place_from(u8 x, u8 y)
{
    copy_place(y, x);
}

/* takes arg[0], arg[1] */
bool entry_animate_step(u8 x, u8 *r_a, bool *r_z)
{
    return animate_step(x, r_a, r_z);
}

void entry_object_moves_y(u8 x)
{
    object_moves_y(x);
}

void entry_gravity(u8 x)
{
    gravity(x);
}

bool entry_gravity_to_limit(u8 x)
{
    return gravity_to_limit(x);
}

/* takes tmp[2], tmp[3], arg[4]; gives arg[3] */
void entry_probe_level(u8 number, u8 x)
{
    probe_level(number, x);
}

/* takes tmp[2], tmp[3] */
bool entry_fall_to_floor(u8 number, u8 x, u8 *r_a)
{
    return fall_to_floor(number, x, r_a);
}

/* takes tmp[2], tmp[3] */
bool entry_fall_and_probe(u8 number, u8 x, u8 *r_a)
{
    return fall_and_probe(number, x, r_a);
}

/* takes tmp[2], tmp[3] */
bool entry_fall_and_probe_middle(u8 number, u8 x)
{
    return fall_and_probe_middle(number, x);
}

/* takes tmp[2], tmp[3], arg[4], spare[0] */
bool entry_fall_probes(u8 x)
{
    return fall_probes(x, NULL);
}

/* ---- the hero ---- */

u8 entry_distance_x(u8 x, bool *r_c)
{
    return distance_x(x, r_c);
}

u8 entry_distance_y(u8 x)
{
    return distance_y(x);
}

u8 entry_way_to_hero(u8 x)
{
    return way_to_hero(x);
}

/* takes tmp[0] */
void entry_hero_and_camera_move(void)
{
    hero_and_camera_move();
}

/* takes tmp[0] */
void entry_hero_free_to_left(u8 x)
{
    hero_free_to_left(x);
}

/* takes tmp[0] */
void entry_hero_free_to_right(u8 x)
{
    hero_free_to_right(x);
}

/* ---- sound, disc and backup RAM ---- */

void entry_sounds_stop(void)
{
    sounds_stop();
}

void entry_play_sound_if_seen(u8 number, u8 x)
{
    play_sound_if_seen(number, x);
}

void entry_speech_play(u8 number)
{
    speech_play(number);
}

void entry_music_play(u8 number)
{
    music_play(number);
}

void entry_music_play_once(u8 number)
{
    music_play_once(number);
}

void entry_music_play_again(void)
{
    music_play_again();
}

void entry_samples_load(u8 area)
{
    samples_load(area);
}

u8 entry_backup_read(void)
{
    return backup_read();
}

u8 entry_backup_write(void)
{
    return backup_write();
}

void entry_backup_format(void)
{
    backup_format();
}

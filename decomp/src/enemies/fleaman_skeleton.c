/* What the fleamen and the skeletons that throw bones have in common in several stages; the stages have the rest
 * of them.
 *
 * A fleaman hops toward the hero, one of five ways: it chooses the jump first, by how near the hero is and by
 * chance. A skeleton walks to and fro at some distance from the hero, stops to throw a bone, and falls into its
 * bones when it is beaten. */
#include "objects.h"

enum { DEAD = 0x80 };                                        /* obj.traits: its life has run out */
enum { SKELETON_FALLS_APART = 6 };                           /* a state */

#define fleaman_jump obj.timer                               /* which jump */
#define skeleton_goes_right obj.v1                           /* it may walk backward */

/* ---- the fleaman ---- */

void fleaman_chooses_jump_0(u8 x)
{
    fleaman_jump[x] = 0;
}
void fleaman_chooses_jump_1(u8 x)
{
    fleaman_jump[x] = 1;
}
void fleaman_chooses_jump_2(u8 x)
{
    fleaman_jump[x] = 2;
}
void fleaman_chooses_jump_3(u8 x)
{
    fleaman_jump[x] = 3;
}
void fleaman_chooses_jump_4(u8 x)
{
    fleaman_jump[x] = 4;
}

/* The table: where the jumps to each side begin in it, then the speeds of each. */
void fleaman_jumps(u8 x, u16 jumps)
{
    u8 at = (fleaman_jump[x] << 2) + rd(jumps + obj.left[x]);
    set_speed_x(x, rd16(jumps + 2 + at));
    set_speed_y(x, rd16(jumps + 4 + at));
    obj.state[x]++;
}

/* ---- the skeleton ---- */

void skeleton_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.timer[x] = 0x50;
}

void skeleton_dies(u8 x)
{
    if (obj.traits[x] & DEAD) obj.state[x] = SKELETON_FALLS_APART;
}

/* A step with each new picture, always facing the hero. */
void skeleton_walks(u8 x, u16 steps, u16 animations)
{
    if (!faces_hero_and_animates(x, 0, animations, NULL)) return;
    obj.speed_x[x] = rd(steps + skeleton_goes_right[x]);
    object_moves_x(x);
}

/* Sine, angles and chance. */
#include "system.h"

enum { HALF_WAVE = 0x56CF };                 /* the sine of the angles from 0 to $7F, 256 times as much, a word each */
enum { ANGLES = 0x58E7 };                    /* of a way that goes 0 to 15 across and 0 to 15 down: 16 rows of 16 */

/* tmp[0] and tmp[1], times the cosine: the result is in arg[4] and arg[5], and what is behind the point in arg[3]. */
void cosine_times(u8 angle)
{
    sine_times(angle + 0x40);
}

void sine_times(u8 angle)
{
    SET16(arg[6], nth(HALF_WAVE, angle));
    multiply_wave();
    if (angle < 0x80) return;
    int product = -(PTR(arg[4]) << 8 | arg[3]);
    arg[3] = product;
    SET16(arg[4], product >> 8);
}

void multiply_wave(void)
{
    uint32_t product = (uint32_t)PTR(tmp[0]) * (PTR(arg[6]) & 0x1FF);      /* a wave is 256 at most */
    arg[3] = product;
    SET16(arg[4], product >> 8);
    arg[2] = PTR(tmp[0]) >> 7;               /* left over from multiplying bit by bit */
}

/* The angle of a way that goes tmp[0] and tmp[1] to the right and tmp[2] and tmp[3] down. To the left and up it is one
 * step off: the original turns the angle round with one too many. */
u8 angle_of_way(void)
{
    bool left = tmp[1] & 0x80, up = tmp[3] & 0x80;
    if (left) SET16(tmp[0], -PTR(tmp[0]));
    if (up) SET16(tmp[2], -PTR(tmp[2]));
    u8 angle = angle_in_quarter();
    if (left && up) return angle + 0x80;
    if (left) return 0x81 - angle;
    if (up) return 1 - angle;
    return angle;
}

/* Right and down: both are halved until the table has them. */
u8 angle_in_quarter(void)
{
    u16 across = PTR(tmp[0]), down = PTR(tmp[2]);
    while ((across | down) > 15) {
        across >>= 1;
        down >>= 1;
    }
    SET16(tmp[0], across);
    SET16(tmp[2], down);
    return rd(ANGLES + down * 16 + across);
}

/* The next random number: four bytes, game.seed and above them game.random, times $01010101, plus 1. It gives back a
 * carry, which some callers take for another random bit, and whether the number is 0. */
bool random_next(bool *r_zero)
{
    uint32_t number = (uint32_t)game.random << 24 | game.seed[2] << 16 | game.seed[1] << 8 | game.seed[0];
    uint64_t sum = (uint32_t)(number + (number << 8 & 0xFFFF0000) + (number << 16 & 0xFF000000));
    sum += (number & 0xFF) * 0x01010100u;
    number = (uint32_t)sum + 1;
    game.seed[0] = number;
    game.seed[1] = number >> 8;
    game.seed[2] = number >> 16;
    game.random = number >> 24;
    if (r_zero) *r_zero = game.random == 0;
    return sum >> 32;
}

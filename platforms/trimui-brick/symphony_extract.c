/* Host helper for the Trimui Brick: reads Symphony's heroes from the player's own SotN disc image
 * (.cue/.chd) and writes symphony_richter.bin / symphony_maria.bin / symphony_alucard.bin into a folder,
 * the same files the game writes into its profile folder. Usage: symphony_extract <disc.cue|.chd> <out dir> */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "symphony.h"

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: %s <sotn.cue|sotn.chd> <out dir>\n", argv[0]); return 2; }
    char dir[1024];
    snprintf(dir, sizeof dir, "%s%s", argv[2], argv[2][strlen(argv[2]) - 1] == '/' ? "" : "/");
    mkdir(argv[2], 0755);
    char err[512] = "";
    unsigned got = 0;
    for (int h = 0; h < SY_HEROES; h++) got |= symphony_read_disc(argv[1], dir, h, err, sizeof err);
    for (int h = 0; h < SY_HEROES; h++) {
        char f[1200]; struct stat st;
        snprintf(f, sizeof f, "%s%s", dir, SYMPHONY[h].file);
        if ((got >> h & 1) && stat(f, &st) == 0)
            printf("%-24s %s: yes, %lld bytes, voice %s\n", SYMPHONY[h].name, SYMPHONY[h].file, (long long)st.st_size,
                   symphony_load(h, dir) && symphony_speaks(h) ? "yes" : "no");
        else
            printf("%-24s %s: no\n", SYMPHONY[h].name, SYMPHONY[h].file);
    }
    if (err[0]) printf("note: %s\n", err);
    return got ? 0 : 1;
}

/* See subdraw.h. */
#include "subdraw.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "theme.h"

#define FONT TH_FONT_SUBS
#define SIZE 0.068f          /* of the picture's height */
#define LINE 0.92f           /* from line to line, in letters' heights */
#define BOTTOM 0.965f        /* the last line's bottom, down the picture */
#define BOTTOM_ABOVE 0.80f   /* ... over the opening's captions (their first row is at 183 of 224) */

/* one line, its bottom middle at (x, y), over a dark edge: a close ring and a fainter one */
static void line_draw(SDL_Renderer *ren, float px, float x, float y, const char *text, float fade)
{
    for (int ring = 1; ring >= 0; ring--) {
        float r = px * (ring ? 0.085f : 0.045f);
        SDL_Color c = {0, 0, 0, (Uint8)((ring ? 90 : 235) * fade)};
        for (int i = 0; i < 12; i++) {
            float a = (float)i * 0.5236f;
            th_text(ren, FONT, px, x + cosf(a) * r, y + sinf(a) * r, c, text, 0.5f, 1.0f, 0, TH_NONE);
        }
    }
    th_text(ren, FONT, px, x, y, th_alpha(TH_TEXT, (int)(255 * fade)), text, 0.5f, 1.0f, 0, TH_NONE);
}

void subtitle_draw(SDL_Renderer *ren, SDL_FRect pic, const char *text, bool above, float fade)
{
    if (!text || !*text || pic.h < 1 || fade <= 0) return;
    char one[256], two[256] = "";
    snprintf(one, sizeof one, "%s", text);
    /* the width a 4:3 picture has, also when it is shown wider */
    float px = pic.h * SIZE, max_w = pic.h * 4 / 3 < pic.w ? pic.h * 4 / 3 : pic.w;
    max_w *= 0.94f;
    if (th_measure(ren, FONT, px, one, 0) > max_w) {   /* two lines, as even as the words allow */
        float best = 1e9f;
        size_t cut = 0;
        for (size_t i = 1; text[i]; i++) {
            if (text[i] != ' ') continue;
            snprintf(one, sizeof one, "%.*s", (int)i, text);
            float a = th_measure(ren, FONT, px, one, 0), b = th_measure(ren, FONT, px, text + i + 1, 0);
            float w = a > b ? a : b;
            if (w < best) { best = w; cut = i; }
        }
        snprintf(one, sizeof one, "%.*s", (int)cut, text);
        if (cut) snprintf(two, sizeof two, "%s", text + cut + 1);
        else snprintf(one, sizeof one, "%s", text);
        if (best > max_w) px *= max_w / best;
    }
    float x = pic.x + pic.w * 0.5f, y = pic.y + pic.h * (above ? BOTTOM_ABOVE : BOTTOM);
    if (two[0]) {
        line_draw(ren, px, x, y, two, fade);
        y -= px * LINE;
    }
    line_draw(ren, px, x, y, one, fade);
}

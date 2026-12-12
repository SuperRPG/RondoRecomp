/* See subtitles.h. */
#include "subtitles.h"

#include <stddef.h>
#include <string.h>

typedef struct Cue {
    float from, to;          /* seconds into the sound: as the words start and end */
    const char *text;
} Cue;

/* ---- CD audio (the track; its scenes) ------------------------------------------------ */

static const Cue OPENING[] = {   /* track 3: the narrator, in German */
    {0.2f, 5.7f, "In the good old days, people still lived quietly and in peace."},
    {7.6f, 12.1f, "No one believed that a threat would ever come."},
    {21.2f, 28.6f, "But behind peace and prosperity there was, and always is, evil."},
    {30.0f, 37.2f, "People begin to turn from prosperity, and call peace decay."},
    {42.0f, 48.6f, "We have gathered here to call upon the powers of darkness with our cursed blood."},
    {50.0f, 55.7f, "We want them to rule the world. Smiling, we await its downfall."},
    {68.8f, 73.5f, "After a hundred years, the evil one has risen again."},
    {74.9f, 80.9f, "He can turn himself into a bat, a wolf, or mist."},
    {81.0f, 88.2f, "He loves the night. He drinks the blood of young women, and lives forever."},
    {90.0f, 97.1f, "The lord of the demon castle, the master of evil: Count Dracula has risen."},
};

static const Cue DUNGEON[] = {   /* track 19: Dracula and Annette */
    {4.5f, 6.9f, "A fine girl..."},
    {8.0f, 15.3f, "The blood of a beautiful woman will surely quench this body's thirst."},
    {15.6f, 17.0f, "Stay away!"},
    {20.9f, 22.9f, "What is there to fear?"},
    {23.7f, 31.9f, "By giving me your blood, you shall gain eternal life and beauty."},
    {32.1f, 34.6f, "It is a simple thing."},
    {35.3f, 39.9f, "And then, let us reign over this world together."},
    {40.7f, 42.9f, "Rather than sink to being a fiend..."},
    {43.2f, 46.5f, "...I would end my life with my own hands."},
    {46.7f, 48.3f, "Very well."},
    {50.7f, 54.7f, "But what is it that makes one a fiend?"},
    {56.6f, 62.6f, "If my very existence is fiendish, then what of the world that desires it?"},
    {62.8f, 68.1f, "Would not every human of this age be a fiend as well?"},
    {68.6f, 73.3f, "It is I who should be the hope of this world."},
    {75.1f, 78.8f, "Do you not think so?"},
    {79.1f, 79.9f, "My lord Count."},
    {81.2f, 81.9f, "What is it?"},
    {82.7f, 84.8f, "There is an intruder in the castle."},
    {86.7f, 87.7f, "I see."},
    {88.6f, 92.8f, "Fate is an amusing thing."},
    {94.3f, 96.3f, "It seems we have been interrupted."},
    {96.5f, 99.9f, "Until later, then. Farewell, my lady."},
    {111.6f, 113.0f, "Save me..."},
    {114.8f, 116.4f, "Richter..."},
};

static const Cue ENDING_RICHTER[] = {   /* track 20 */
    {7.2f, 11.2f, "So I fall to the blood of the Belmonts once again."},
    {12.6f, 16.6f, "Perhaps this, too, is fate."},
    {17.9f, 21.3f, "Perish! This world is no place for you!"},
    {24.3f, 29.2f, "It is not by my own power that I rise."},
    {30.2f, 33.3f, "It is greedy humans who bring me back."},
    {34.1f, 36.7f, "And so I lead them by power..."},
    {37.3f, 40.3f, "...and power becomes the only justice."},
    {40.4f, 42.0f, "That's nothing but your own excuse!"},
    {42.5f, 46.8f, "People who share a belief seek each other out, gather, and walk on together."},
    {47.3f, 49.6f, "That must never be turned to evil!"},
    {52.7f, 55.7f, "And yet, here I am."},
    {56.6f, 60.6f, "Have you no desires of your own?"},
    {61.6f, 62.2f, "I..."},
    {63.1f, 67.4f, "You humans have advanced through desire..."},
    {67.6f, 70.8f, "...and have been led by faith."},
    {71.2f, 76.1f, "Can I truly be called evil, then?"},
    {76.8f, 79.3f, "But people can't be led by force!"},
    {79.8f, 84.2f, "They can be led only because there are things they honor, respect and cherish!"},
    {84.8f, 87.3f, "What is evil will perish one day!"},
    {88.2f, 91.9f, "I see... Perhaps it will."},
    {93.6f, 97.8f, "Descendant of the Belmonts, we shall meet again."},
};

static const Cue ENDING_MARIA[] = {   /* track 21 */
    {5.8f, 9.8f, "So I fall to the blood of the Belmonts once again."},
    {11.0f, 14.6f, "Perhaps this, too, is fate."},
    {16.0f, 17.7f, "It's your own fault!"},
    {17.8f, 19.8f, "You're the one being mean to everybody!"},
    {22.7f, 27.3f, "It is not by my own power that I rise."},
    {28.1f, 31.6f, "It is greedy humans who bring me back."},
    {32.0f, 37.8f, "And so I lead them by power, and power becomes the only justice."},
    {38.6f, 40.6f, "I don't understand any of that!"},
    {40.9f, 44.6f, "You can make it sound as hard as you like, but bad is still bad!"},
    {51.7f, 57.3f, "As long as there are greedy humans, I will rise again."},
    {58.5f, 61.7f, "Remember that much well."},
    {68.8f, 72.0f, "You have entertained me quite well."},
    {72.5f, 76.4f, "Descendant of the Belmonts, we shall meet again!"},
    {77.4f, 79.4f, "What's so funny!?"},
    {110.5f, 114.8f, "Ah! It's coming down! Everybody, hurry, let's get out of here!"},
};

/* ---- voices streamed from the disc: the rescues (the stream's first sector) ------------- */

static const Cue MARIA_RICHTER[] = {
    {20.5f, 22.6f, "Who are you, mister?"},
    {23.8f, 24.6f, "Are you good?"},
    {26.7f, 31.4f, "I'm Richter Belmont, a vampire hunter."},
    {31.6f, 32.3f, "And you?"},
    {45.4f, 47.2f, "I'm Maria Renard!"},
    {47.8f, 50.8f, "Big sis Annette told me about you!"},
    {51.7f, 55.5f, "I came to beat up the bad old man, but he caught me."},
    {57.2f, 59.5f, "My family are vampire hunters too, you know!"},
    {60.1f, 61.7f, "So now we're friends!"},
    {62.5f, 63.5f, "Friends, huh."},
    {65.3f, 67.9f, "But Maria, this is still too much for you."},
    {68.4f, 71.1f, "Leave beating up the bad old man to me."},
    {74.5f, 77.6f, "It is not! I'll be just fine!"},
};

static const Cue TERA_RICHTER[] = {
    {10.7f, 11.4f, "Who's there?"},
    {20.0f, 22.1f, "Truly, this is help from heaven."},
    {22.3f, 26.0f, "You are my savior, sent by God."},
    {27.3f, 29.3f, "The way here is safe now."},
    {30.1f, 32.3f, "Hurry back to the village, all right?"},
    {34.1f, 35.3f, "Um... and you are?"},
    {37.0f, 40.1f, "Richter Belmont, vampire hunter."},
    {40.6f, 44.6f, "Richter... may God protect you."},
};

static const Cue TERA_MARIA[] = {
    {11.9f, 12.6f, "Who's there?"},
    {20.7f, 22.7f, "Truly, this is help from heaven."},
    {22.8f, 25.5f, "You must be an angel."},
    {26.6f, 29.0f, "Hurry on back to the village, miss."},
    {29.2f, 30.4f, "And take care!"},
    {30.6f, 33.3f, "Oh... what is your name?"},
    {35.2f, 36.5f, "Maria Renard."},
    {37.1f, 38.6f, "I'm a vampire hunter!"},
    {39.1f, 41.0f, "Maria..."},
    {42.0f, 44.4f, "God is watching over you."},
};

static const Cue IRIS_RICHTER[] = {
    {1.4f, 3.7f, "You... You're human?"},
    {5.0f, 6.4f, "Did you come to save me?"},
    {7.1f, 7.7f, "Yeah."},
    {8.4f, 10.3f, "Oh, you're hurt!"},
    {10.6f, 11.8f, "No, I'm fine."},
    {12.4f, 14.2f, "This hardly counts as a wound."},
    {15.0f, 15.6f, "Bye, then."},
    {15.7f, 19.7f, "Ah, wait! I'm a doctor's daughter, you know."},
    {22.0f, 22.9f, "There, that will do."},
    {23.5f, 24.0f, "Thanks."},
    {24.3f, 27.9f, "No, I'm the one who should be thanking you. Thank you so much."},
    {28.2f, 30.4f, "You're going on ahead, aren't you?"},
    {30.6f, 33.1f, "Please, stay safe."},
};

static const Cue IRIS_MARIA[] = {
    {0.3f, 3.6f, "Oh? What are you doing here?"},
    {5.5f, 8.8f, "Could it be... you came to save me?"},
    {8.9f, 9.6f, "Uh-huh!"},
    {9.7f, 11.7f, "Oh, are you hurt?"},
    {11.8f, 14.7f, "Yeah, but I'm okay!"},
    {14.8f, 17.1f, "Ah, I have to get going."},
    {17.2f, 18.2f, "Bye!"},
    {18.3f, 21.6f, "Wait! I'm a doctor's daughter, you know."},
    {22.6f, 23.7f, "There, all done."},
    {23.8f, 26.6f, "Yay! Thank you, miss!"},
    {26.7f, 30.9f, "No, I'm the one who should be thanking you. Thank you so much."},
    {32.0f, 33.5f, "It's very dangerous here."},
    {34.1f, 35.3f, "Take care."},
};

static const Cue ANNETTE_RICHTER[] = {
    {1.6f, 2.7f, "Annette!"},
    {3.6f, 4.5f, "Richter!"},
    {12.3f, 13.3f, "Are you hurt?"},
    {14.6f, 16.0f, "No. And you?"},
    {17.7f, 18.6f, "Me? I'm fine."},
    {19.9f, 22.5f, "I'm brimming with vampire hunter's blood."},
    {22.7f, 25.0f, "Losing a little does me good."},
    {25.4f, 26.4f, "Oh, you..."},
    {29.1f, 30.6f, "You go back to the village."},
    {31.1f, 32.9f, "I'm going on ahead."},
    {33.2f, 35.5f, "It's the end of a hundred-year blood feud."},
    {35.7f, 36.4f, "Then..."},
    {36.6f, 37.2f, "Yes."},
    {38.0f, 39.5f, "I'll slay him myself."},
    {39.6f, 41.5f, "No! It's too dangerous!"},
    {41.8f, 43.8f, "But it's my destiny."},
    {44.5f, 47.3f, "And his blood is calling to me."},
    {48.5f, 49.9f, "The way here is safe."},
    {50.0f, 51.2f, "Go, quickly!"},
    {51.5f, 54.6f, "Richter! Wait! Richter!"},
    {56.5f, 60.0f, "Be safe... please, come back safe..."},
    {62.6f, 63.6f, "I beg you..."},
};

static const Cue ANNETTE_MARIA[] = {
    {0.2f, 1.3f, "Big sis!"},
    {1.5f, 3.5f, "M-Maria!"},
    {8.8f, 10.2f, "Are you all right, Maria?"},
    {11.1f, 12.6f, "Yep, I'm totally fine!"},
    {12.7f, 18.1f, "I've got the same vampire hunter's blood in me as he does, after all!"},
    {18.6f, 21.2f, "He must be fighting somewhere right now, too."},
    {21.4f, 23.3f, "Richter is here!?"},
    {24.5f, 25.5f, "Oh, my."},
    {25.9f, 29.0f, "You'd rather it wasn't me who came to save you, huh?"},
    {29.1f, 31.1f, "That's not true."},
    {31.5f, 33.3f, "Thank you, Maria."},
    {33.4f, 36.4f, "Come, let's go home."},
    {36.5f, 37.4f, "Not yet."},
    {38.0f, 40.8f, "There's still something I have to do."},
    {41.2f, 43.0f, "You go on home ahead of me."},
    {44.4f, 47.6f, "I'm going to give that vampire a good beating!"},
    {47.9f, 48.7f, "Bye!"},
    {49.5f, 50.4f, "Maria!"},
    {52.0f, 56.2f, "Honestly... she's just as reckless as Richter."},
};

/* ---- voice clips in the stages and menus (a checksum of the clip) ----------------------- */

static const Cue DEATH_START[] = {{0.3f, 5.4f, "Let me put your strength to the test."}};
static const Cue DEATH_END[] = {{0.2f, 4.2f, "Next time, it will not go like this!"}};
static const Cue DEATH_GUARD[] = {{0.1f, 2.9f, "You shall go no further."}};
static const Cue DRACULA_CHANGE[] = {{0.1f, 2.7f, "Give me power!"}};
static const Cue DRACULA_END[] = {{0.1f, 2.4f, "I, of all beings...!"}};
static const Cue PICK_RICHTER[] = {{0.0f, 1.1f, "Leave it to me."}};
static const Cue PICK_MARIA[] = {{0.0f, 1.7f, "Yay!"}};

enum { TRACK, STREAM, CLIP };
typedef struct Source {
    int kind;
    uint32_t id;
    bool japanese;           /* only on the Japanese disc (a clip's checksum says which it is) */
    bool above;
    const Cue *cues;
    int n;
} Source;
#define CUES(a) a, (int)(sizeof a / sizeof a[0])
static const Source SOURCES[] = {
    {TRACK, 3, true, true, CUES(OPENING)},
    {TRACK, 19, true, false, CUES(DUNGEON)},
    {TRACK, 20, true, false, CUES(ENDING_RICHTER)},
    {TRACK, 21, true, false, CUES(ENDING_MARIA)},
    {STREAM, 0x2257, true, false, CUES(MARIA_RICHTER)},
    {STREAM, 0x24BE, true, false, CUES(TERA_RICHTER)},
    {STREAM, 0x2402, true, false, CUES(TERA_MARIA)},
    {STREAM, 0x215A, true, false, CUES(IRIS_RICHTER)},
    {STREAM, 0x20C8, true, false, CUES(IRIS_MARIA)},
    {STREAM, 0x1F51, true, false, CUES(ANNETTE_RICHTER)},
    {STREAM, 0x1E71, true, false, CUES(ANNETTE_MARIA)},
    {CLIP, 0x860E017A, false, false, CUES(DEATH_START)},
    {CLIP, 0xE7EA9440, false, false, CUES(DEATH_END)},
    {CLIP, 0xD5FFBC49, false, false, CUES(DEATH_GUARD)},
    {CLIP, 0xF38069C1, false, false, CUES(DRACULA_CHANGE)},
    {CLIP, 0xDDE2F4E2, false, false, CUES(DRACULA_END)},
    {CLIP, 0x0DD8D661, false, false, CUES(PICK_RICHTER)},   /* (the file menu's character pick) */
    {CLIP, 0xA6ECC33C, false, false, CUES(PICK_MARIA)},
};

/* ---- which line --------------------------------------------------------------------- */

#define FADE 0.12f           /* seconds a line takes to come or go */

/* A line stays up long enough to read (about 17 letters a second) if the next one lets it. */
static float cue_end(const Cue *c, const Cue *next)
{
    float end = c->to + 0.35f, read = c->from + 0.7f + (float)strlen(c->text) / 17.0f;
    if (end < read) end = read;
    if (next && end > next->from - 0.04f) end = next->from - 0.04f;
    return end;
}

static const char *line_at(const Source *s, float t, bool *above, float *fade)
{
    for (int i = 0; i < s->n; i++) {
        const Cue *c = &s->cues[i];
        float end = cue_end(c, i + 1 < s->n ? c + 1 : NULL);
        if (t < c->from || t >= end) continue;
        float in = (t - c->from) / FADE, out = (end - t) / FADE, f = in < out ? in : out;
        *fade = f > 1 ? 1 : f;
        *above = s->above;
        return c->text;
    }
    return NULL;
}

static const Source *source(int kind, uint32_t id, bool japanese)
{
    for (size_t i = 0; i < sizeof SOURCES / sizeof SOURCES[0]; i++)
        if (SOURCES[i].kind == kind && SOURCES[i].id == id && (japanese || !SOURCES[i].japanese)) return &SOURCES[i];
    return NULL;
}

static uint32_t clip_sum(const Pce *p)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < p->snd.ad_len; i++) h = (h ^ p->adpcm[(uint16_t)(p->snd.ad_start + i)]) * 16777619u;
    return h;
}

const char *subtitles_line(const Pce *p, bool japanese, bool *above, float *fade)
{
    const Sound *s = &p->snd;
    *above = false;
    *fade = 0;
    if (s->ad_playing && s->ad_len >= s->ad_left) {
        uint32_t done = s->ad_len - s->ad_left;
        float t = (float)done * 2.0f * (float)(16 - s->ad_rate) / 32000.0f;
        const Source *src = NULL;
        if (s->ad_stream) {
            src = source(STREAM, (uint32_t)(s->ad_stream_lba - (int)(done / 2048) - p->cd_base[0]), japanese);
        } else {
            /* (the clip is summed once, as it starts: a later start or another clip sums again) */
            static uint32_t sum, at_len, last = UINT32_MAX;
            static uint16_t at_start;
            if (done < last || s->ad_len != at_len || s->ad_start != at_start) {
                sum = clip_sum(p);
                at_len = s->ad_len;
                at_start = s->ad_start;
            }
            last = done;
            src = source(CLIP, sum, japanese);
        }
        const char *l = src ? line_at(src, t, above, fade) : NULL;
        if (l) return l;
    }
    if (p->cdda.playing) {
        const DiscTrack *t = disc_track_at(&p->disc, p->cdda.start_lba);
        const Source *src = t ? source(TRACK, (uint32_t)t->number, japanese) : NULL;
        if (src) return line_at(src, (float)((double)(p->cdda.pos - (int64_t)t->lba * 588) / 44100.0), above, fade);
    }
    return NULL;
}

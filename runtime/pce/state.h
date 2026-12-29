/* Machine state snapshots (save states, rewind) and the XOR-delta codec they share. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pce.h"

size_t pce_state_size(void);
/* As stored in files: without the part of the picture past 512 pixels a line (always zero in a snapshot),
 * so that they fit every version. unpack: a packed one, in a buffer of pce_state_size(), back to its size. */
size_t pce_state_packed_size(void);
void pce_state_pack(uint8_t *snap);
void pce_state_unpack(uint8_t *snap);
/* Copy the machine state into out (pce_state_size() bytes). Host-side fields (pointers,
 * disc handles, framebuffer, audio output queue, diagnostics) are zeroed, so
 * snapshots are comparable across sessions and differ little from frame to frame.
 *
 * With a program in C (pce_set_program) it is the machine as it was at the last blank at which that rested, for what
 * is under way in C is on its own stack and can't be kept. Restoring it plays the rest of that frame, with the pad it
 * had: then all is as when it was captured. (In a frame that takes long, longer than a picture, the last blank is a
 * few pictures back, and so is the state.) */
void pce_state_capture(const Pce *p, uint8_t *out);
/* Restore a captured state into p, keeping p's host-side fields. */
void pce_state_restore(Pce *p, const uint8_t *in);
/* Called when a state is back, before the rest of its frame is played: for a host with a hand in what the program does,
 * which the state may need otherwise than the frame before it did. */
void pce_state_tell(void (*restored)(Pce *p));
/* For the machine: this is such a moment; and there is none that counts any more. */
void pce_state_keep(const Pce *p);
void pce_state_keep_none(void);

/* Memory of the host's that goes with the machine's states: a few pieces, always the same ones in the same order,
 * 100 KB in all. In files it is a part of its own, which older versions pass over; all zero after a state without it. */
void pce_add_state_extra(void *bytes, size_t size);
/* The runtime's own: the sprites added to the game's. */
void vdc_sprites_go_with_states(void);

/* Save-state files: header (format, state size, disc id) + delta-coded snapshot. */
bool pce_state_save(const Pce *p, const char *path, uint64_t disc_id, char *err, int err_len);
bool pce_state_load(Pce *p, const char *path, uint64_t disc_id, char *err, int err_len);

/* XOR-delta codec: delta_encode writes a ^ b as (zero run, literal run) tokens and returns
 * the encoded length (out needs delta_bound(n) bytes); delta_apply XORs it into dst. */
size_t delta_bound(size_t n);
size_t delta_encode(const uint8_t *a, const uint8_t *b, size_t n, uint8_t *out);
void delta_apply(uint8_t *dst, size_t n, const uint8_t *code, size_t len);

/* ---- rewind ------------------------------------------------------------------------- */

typedef struct RewindFrame RewindFrame;

typedef struct Rewind {
    size_t size;                 /* snapshot size */
    uint8_t *cur, *tmp, *code;   /* cur: snapshot of the newest recorded state */
    RewindFrame **frames;        /* ring of per-frame deltas, newest at head - 1 */
    int cap, head, count;
    size_t bytes, budget;
} Rewind;

bool rewind_init(Rewind *r, size_t budget_bytes, int max_frames);
void rewind_free(Rewind *r);
/* Forget the history; the current state becomes the starting point. */
void rewind_reset(Rewind *r, const Pce *p);
/* Call after each frame, with the input that was used during it. */
void rewind_record(Rewind *r, const Pce *p, uint8_t pad);
/* Step r->cur one frame back. Returns false when the history is used up; *pad receives
 * the input of the frame that was undone. */
bool rewind_step(Rewind *r, uint8_t *pad);
int rewind_frames(const Rewind *r);

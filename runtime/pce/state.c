/* Save states and rewind. See state.h. */
#include "state.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define STATE_MAGIC "RRSTATE"
#define STATE_FORMAT 1

/* In a file the picture (all zero there) keeps the 512 pixels a line it had to 1.6, so that states go
 * from one version to the other. */
#define FILE_FB_W 512
enum {
    FB_END = offsetof(Pce, vdc.fb) + FILE_FB_W * PCE_FB_MAX_H * 4,
    FB_MORE = (PCE_FB_MAX_W - FILE_FB_W) * PCE_FB_MAX_H * 4,
    FILE_SIZE = sizeof(Pce) - FB_MORE,
};

size_t pce_state_size(void) { return sizeof(Pce); }
size_t pce_state_packed_size(void) { return FILE_SIZE; }
void pce_state_pack(uint8_t *snap) { memmove(snap + FB_END, snap + FB_END + FB_MORE, sizeof(Pce) - FB_END - FB_MORE); }
void pce_state_unpack(uint8_t *snap)
{
    memmove(snap + FB_END + FB_MORE, snap + FB_END, sizeof(Pce) - FB_END - FB_MORE);
    memset(snap + FB_END, 0, FB_MORE);
}

enum { EXTRAS = 32 };
static struct { uint8_t *bytes; size_t size; } extras[EXTRAS];
static size_t extra_size;
void pce_add_state_extra(void *bytes, size_t size)
{
    int n = 0;
    while (n < EXTRAS && extras[n].bytes && extras[n].bytes != bytes) n++;
    if (n < EXTRAS && extras[n].bytes) return;
    if (n == EXTRAS || extra_size + size > FB_MORE) {
        fprintf(stderr, "save states: no room for %zu more bytes\n", size);
        return;
    }
    extras[n].bytes = bytes;
    extras[n].size = size;
    extra_size += size;
}
/* (in a snapshot it is where a file has nothing) */
static uint8_t *extra_in(uint8_t *snap) { return snap + FB_END; }
static void get_extras(uint8_t *to)
{
    for (int n = 0; n < EXTRAS && extras[n].bytes; to += extras[n++].size) memcpy(to, extras[n].bytes, extras[n].size);
}
static void put_extras(const uint8_t *from)
{
    for (int n = 0; n < EXTRAS && extras[n].bytes; from += extras[n++].size) memcpy(extras[n].bytes, from, extras[n].size);
}

/* Host-side fields: not part of the emulated machine. */
static void clear_host_fields(Pce *q)
{
    memset(&q->disc, 0, sizeof q->disc);
    memset(q->page, 0, sizeof q->page);
    memset(q->page_ro, 0, sizeof q->page_ro);
    q->real_bios = NULL;
    memset(&q->cpu.bus, 0, sizeof q->cpu.bus);
    memset(q->cpu.page_ptr, 0, sizeof q->cpu.page_ptr);
    memset(q->cpu.page_ram, 0, sizeof q->cpu.page_ram);
    memset(q->vdc.fb, 0, sizeof q->vdc.fb);
    q->vdc.wide = q->vdc.fb_wide = 0;
    q->vdc.wide_x0 = q->vdc.wide_x1 = 0;
    q->vdc.fb_w = 256;
    q->snd.ram = NULL;
    q->snd.disc = NULL;
    memset(q->snd.ring, 0, sizeof q->snd.ring);
    q->snd.head = q->snd.count = 0;
    q->snd.psg_writes = q->snd.psg_samples = q->snd.adpcm_samples = 0;
    q->snd.lfo_used = false;
    q->bram_dirty = false;
    q->mute_cdda = false;
    q->log_bios = q->log_bios_all = false;
    memset(q->bios_calls, 0, sizeof q->bios_calls);
    q->unhandled_io = 0;
    memset(q->irq_taken, 0, sizeof q->irq_taken);
    q->joy_reads = 0;
    q->on_step = NULL;
    q->on_step_ctx = NULL;
    q->on_entry = NULL;
    q->on_entry_ctx = NULL;
}

static void take(const Pce *p, uint8_t *out)
{
    memcpy(out, p, offsetof(Pce, vdc.fb));           /* (all but the picture, which is big) */
    memcpy(out + offsetof(Pce, vdc.fb_w), &p->vdc.fb_w, sizeof(Pce) - offsetof(Pce, vdc.fb_w));
    clear_host_fields((Pce *)out);
    get_extras(extra_in(out));
}

static uint8_t *kept;                /* pce_state_keep's, and of which machine */
static const Pce *kept_of;
void pce_state_keep(const Pce *p)
{
    if (!kept) kept = malloc(sizeof(Pce));
    if (kept) take(p, kept);
    kept_of = kept ? p : NULL;
}
void pce_state_keep_none(void) { kept_of = NULL; }

void pce_state_capture(const Pce *p, uint8_t *out)
{
    if (kept_of == p) memcpy(out, kept, sizeof(Pce));
    else take(p, out);
}

static void (*tell_restored)(Pce *p);
void pce_state_tell(void (*restored)(Pce *p)) { tell_restored = restored; }

void pce_state_restore(Pce *p, const uint8_t *in)
{
    static Pce keep;
    memcpy(&keep, p, sizeof(Pce));
    memcpy(p, in, sizeof(Pce));
    /* put the host-side fields back */
    memcpy(&p->disc, &keep.disc, sizeof p->disc);
    memcpy(p->page, keep.page, sizeof p->page);
    memcpy(p->page_ro, keep.page_ro, sizeof p->page_ro);
    p->real_bios = keep.real_bios;
    p->cpu.bus = keep.cpu.bus;
    memcpy(p->cpu.page_ptr, keep.cpu.page_ptr, sizeof p->cpu.page_ptr);
    memcpy(p->cpu.page_ram, keep.cpu.page_ram, sizeof p->cpu.page_ram);
    put_extras(in + FB_END);
    memcpy(p->vdc.fb, keep.vdc.fb, sizeof p->vdc.fb);
    p->vdc.wide = keep.vdc.wide;
    p->vdc.fb_wide = keep.vdc.fb_wide;
    p->vdc.wide_x0 = keep.vdc.wide_x0;
    p->vdc.wide_x1 = keep.vdc.wide_x1;
    p->vdc.fb_w = keep.vdc.fb_w;
    p->snd.ram = keep.snd.ram;
    p->snd.disc = &p->disc;
    memcpy(p->snd.ring, keep.snd.ring, sizeof p->snd.ring);
    p->snd.head = keep.snd.head;
    p->snd.count = keep.snd.count;
    p->snd.psg_writes = keep.snd.psg_writes;
    p->snd.psg_samples = keep.snd.psg_samples;
    p->snd.adpcm_samples = keep.snd.adpcm_samples;
    p->snd.lfo_used = keep.snd.lfo_used;
    p->pad = keep.pad;
    p->bram_dirty = keep.bram_dirty;
    p->mute_cdda = keep.mute_cdda;
    p->log_bios = keep.log_bios;
    p->log_bios_all = keep.log_bios_all;
    memcpy(p->bios_calls, keep.bios_calls, sizeof p->bios_calls);
    p->unhandled_io = keep.unhandled_io;
    memcpy(p->irq_taken, keep.irq_taken, sizeof p->irq_taken);
    p->joy_reads = keep.joy_reads;
    p->on_step = keep.on_step;
    p->on_step_ctx = keep.on_step_ctx;
    p->on_entry = keep.on_entry;
    p->on_entry_ctx = keep.on_entry_ctx;
    pce_restored(p);
    if (tell_restored) tell_restored(p);
    if (pce_at_blank(p)) {
        p->pad = ((const Pce *)in)->pad;
        pce_state_keep(p);
        pce_finish_frame(p);
        p->pad = keep.pad;
        p->bram_dirty = keep.bram_dirty;
    }
}

/* ---- XOR-delta codec ------------------------------------------------------------------ */

static uint8_t *put_varint(uint8_t *o, size_t v)
{
    while (v >= 0x80) { *o++ = (uint8_t)(v | 0x80); v >>= 7; }
    *o++ = (uint8_t)v;
    return o;
}

static const uint8_t *get_varint(const uint8_t *i, const uint8_t *end, size_t *v)
{
    size_t r = 0;
    int shift = 0;
    while (i < end) {
        uint8_t b = *i++;
        r |= (size_t)(b & 0x7F) << shift;
        if (!(b & 0x80)) break;
        shift += 7;
    }
    *v = r;
    return i;
}

size_t delta_bound(size_t n) { return n + n / 8 + 64; }

/* first index >= i where a and b differ (word at a time) */
static size_t next_diff(const uint8_t *a, const uint8_t *b, size_t i, size_t n)
{
    while (i + 8 <= n) {
        uint64_t x, y;
        memcpy(&x, a + i, 8);
        memcpy(&y, b + i, 8);
        if (x != y) break;
        i += 8;
    }
    while (i < n && a[i] == b[i]) i++;
    return i;
}

size_t delta_encode(const uint8_t *a, const uint8_t *b, size_t n, uint8_t *out)
{
    uint8_t *o = out;
    size_t i = 0;
    while (i < n) {
        size_t d = next_diff(a, b, i, n);
        if (d == n) break;
        /* literal run: until 8 equal bytes in a row (or the end) */
        size_t e = d, same = 0;
        while (e < n) {
            if (a[e] == b[e]) { if (++same == 8) { e -= 7; break; } }
            else same = 0;
            e++;
        }
        if (e > n) e = n;
        while (e > d && a[e - 1] == b[e - 1]) e--;   /* trailing equal bytes belong to the next gap */
        o = put_varint(o, d - i);
        o = put_varint(o, e - d);
        for (size_t k = d; k < e; k++) *o++ = (uint8_t)(a[k] ^ b[k]);
        i = e;
    }
    return (size_t)(o - out);
}

void delta_apply(uint8_t *dst, size_t n, const uint8_t *code, size_t len)
{
    const uint8_t *i = code, *end = code + len;
    size_t pos = 0;
    while (i < end) {
        size_t gap, lit;
        i = get_varint(i, end, &gap);
        i = get_varint(i, end, &lit);
        pos += gap;
        if (pos + lit > n || i + lit > end) return;   /* corrupt: stop */
        for (size_t k = 0; k < lit; k++) dst[pos + k] ^= i[k];
        i += lit;
        pos += lit;
    }
}

/* ---- save-state files ------------------------------------------------------------------ */

typedef struct StateHeader {
    char magic[8];
    uint32_t format;
    uint32_t state_size;
    uint64_t disc_id;
    uint64_t code_len;
} StateHeader;

/* What follows it, if anything: the host's part. */
#define EXTRA_MAGIC "RREXTR2"
typedef struct ExtraHeader {
    char magic[8];
    uint32_t size, code_len;
} ExtraHeader;

/* `all`: as it was at the same moment as the machine */
static bool write_extra(FILE *f, const uint8_t *all)
{
    if (!extra_size) return true;
    uint8_t *zero = calloc(1, extra_size), *code = malloc(delta_bound(extra_size));
    ExtraHeader h = {.size = (uint32_t)extra_size};
    memcpy(h.magic, EXTRA_MAGIC, sizeof EXTRA_MAGIC);
    bool ok = zero && code;
    if (ok) {
        h.code_len = (uint32_t)delta_encode(all, zero, extra_size, code);
        ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(code, 1, h.code_len, f) == h.code_len;
    }
    free(zero);
    free(code);
    return ok;
}

/* into an unpacked snapshot */
static void read_extra(FILE *f, uint8_t *snap)
{
    ExtraHeader h;
    if (!extra_size || fread(&h, sizeof h, 1, f) != 1 || memcmp(h.magic, EXTRA_MAGIC, sizeof EXTRA_MAGIC)) return;
    if (h.size > extra_size || h.code_len > delta_bound(h.size)) return;     /* (less: a state from before the last pieces) */
    uint8_t *code = malloc(h.code_len ? h.code_len : 1);
    if (code && fread(code, 1, h.code_len, f) == h.code_len) delta_apply(extra_in(snap), h.size, code, h.code_len);
    free(code);
}

bool pce_state_save(const Pce *p, const char *path, uint64_t disc_id, char *err, int err_len)
{
    size_t n = sizeof(Pce);
    uint8_t *snap = malloc(n), *zero = calloc(1, n), *code = malloc(delta_bound(n)), *extra = malloc(extra_size + 1);
    bool ok = false;
    if (snap && zero && code && extra) {
        pce_state_capture(p, snap);
        memcpy(extra, extra_in(snap), extra_size);
        pce_state_pack(snap);
        n = FILE_SIZE;
        StateHeader h;
        memset(&h, 0, sizeof h);
        memcpy(h.magic, STATE_MAGIC, sizeof STATE_MAGIC);
        h.format = STATE_FORMAT;
        h.state_size = (uint32_t)n;
        h.disc_id = disc_id;
        h.code_len = delta_encode(snap, zero, n, code);
        FILE *f = fopen(path, "wb");
        if (f) {
            ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(code, 1, h.code_len, f) == h.code_len && write_extra(f, extra);
            ok = (fclose(f) == 0) && ok;
        }
        if (!ok) snprintf(err, (size_t)err_len, "cannot write %s", path);
    } else {
        snprintf(err, (size_t)err_len, "out of memory");
    }
    free(snap);
    free(zero);
    free(code);
    free(extra);
    return ok;
}

bool pce_state_load(Pce *p, const char *path, uint64_t disc_id, char *err, int err_len)
{
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, (size_t)err_len, "no saved state in this slot"); return false; }
    StateHeader h;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magic, STATE_MAGIC, sizeof STATE_MAGIC);
    if (!ok) { fclose(f); snprintf(err, (size_t)err_len, "not a RondoRecomp save state"); return false; }
    if (h.format != STATE_FORMAT || h.state_size != FILE_SIZE) {
        fclose(f);
        snprintf(err, (size_t)err_len, "saved by a different version of RondoRecomp");
        return false;
    }
    if (h.disc_id != disc_id) { fclose(f); snprintf(err, (size_t)err_len, "saved from a different disc"); return false; }
    size_t n = sizeof(Pce);
    uint8_t *snap = calloc(1, n), *code = malloc(h.code_len ? h.code_len : 1);
    ok = snap && code && fread(code, 1, h.code_len, f) == h.code_len;
    if (ok) {
        delta_apply(snap, FILE_SIZE, code, h.code_len);
        pce_state_unpack(snap);
        read_extra(f, snap);
        pce_state_restore(p, snap);
    } else {
        snprintf(err, (size_t)err_len, "cannot read %s", path);
    }
    fclose(f);
    free(snap);
    free(code);
    return ok;
}

/* ---- rewind ------------------------------------------------------------------------------ */

struct RewindFrame {
    uint32_t len;
    uint8_t pad;
    uint8_t data[];
};

bool rewind_init(Rewind *r, size_t budget_bytes, int max_frames)
{
    memset(r, 0, sizeof *r);
    r->size = sizeof(Pce);
    r->cur = malloc(r->size);
    r->tmp = malloc(r->size);
    r->code = malloc(delta_bound(r->size));
    r->frames = calloc((size_t)max_frames, sizeof *r->frames);
    r->cap = max_frames;
    r->budget = budget_bytes;
    return r->cur && r->tmp && r->code && r->frames;
}

static void drop_oldest(Rewind *r)
{
    int i = (r->head - r->count + r->cap) % r->cap;
    r->bytes -= r->frames[i]->len;
    free(r->frames[i]);
    r->frames[i] = NULL;
    r->count--;
}

void rewind_free(Rewind *r)
{
    while (r->count) drop_oldest(r);
    free(r->cur);
    free(r->tmp);
    free(r->code);
    free(r->frames);
    memset(r, 0, sizeof *r);
}

void rewind_reset(Rewind *r, const Pce *p)
{
    while (r->count) drop_oldest(r);
    r->head = 0;
    pce_state_capture(p, r->cur);
}

void rewind_record(Rewind *r, const Pce *p, uint8_t pad)
{
    pce_state_capture(p, r->tmp);
    size_t len = delta_encode(r->tmp, r->cur, r->size, r->code);
    RewindFrame *fr = malloc(sizeof *fr + len);
    if (!fr) return;
    fr->len = (uint32_t)len;
    fr->pad = pad;
    memcpy(fr->data, r->code, len);
    while (r->count && (r->count == r->cap || r->bytes + len > r->budget)) drop_oldest(r);
    r->frames[r->head] = fr;
    r->head = (r->head + 1) % r->cap;
    r->count++;
    r->bytes += len;
    uint8_t *t = r->cur;
    r->cur = r->tmp;
    r->tmp = t;
}

bool rewind_step(Rewind *r, uint8_t *pad)
{
    if (!r->count) return false;
    r->head = (r->head - 1 + r->cap) % r->cap;
    RewindFrame *fr = r->frames[r->head];
    delta_apply(r->cur, r->size, fr->data, fr->len);
    if (pad) *pad = fr->pad;
    r->bytes -= fr->len;
    free(fr);
    r->frames[r->head] = NULL;
    r->count--;
    return true;
}

int rewind_frames(const Rewind *r) { return r->count; }

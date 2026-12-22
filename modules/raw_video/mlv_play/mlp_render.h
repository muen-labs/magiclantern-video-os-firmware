/*
 * MLP: fast RAW -> YUV422 preview for mlv_play.
 *
 * Plain C, no camera headers, so the same code runs in the host tests
 * (build_tools/test_mlp_render.py).
 *
 * Input: one frame, either
 *   - ML packed RAW (10, 12 or 14 bits, MSB-first bit stream in 16-bit
 *     little-endian words, as written by mlv_lite/mlv_rec), or
 *   - 16 bits per pixel, as written by Canon's lossless decoder when it is
 *     asked to unpack (the decoder does the unpacking in hardware).
 * Output: UYVY words (two display pixels per word) in the LCD YUV buffer.
 *
 * Gamma and white balance (2,1,2) follow the core's raw_preview_color_work,
 * but the curves are built once per black/white level instead of per frame,
 * and the source position of every display column is computed once per
 * geometry, not per frame.
 *
 * This file is GPL-2.0-or-later, like the rest of mlv_play.
 */

#ifndef _mlp_render_h_
#define _mlp_render_h_

#include <stdint.h>

#define MLP_LUT_BITS 10
#define MLP_LUT_SIZE (1 << MLP_LUT_BITS)

/*
 * One entry per LUT bucket: the two gamma curves and three pre-multiplied Y
 * contributions.  16-bit RGB->YUV uses this interleaved layout so the whole
 * table needs one base register in the hot loop (the 70D has only 16 of them).
 *
 * yr/yg/yb hold (coefficient * gamma) >> 2.  Their sum << 2 is the 10-bit
 * precision Y value; it comes out within 3 LSB of the exact 8-bit mapping.
 */
struct mlp_entry
{
    uint8_t rb;                 /* red and blue: +1 EV, like the core preview */
    uint8_t g;                  /* green */
    uint16_t yr;                /* 306 * rb >> 2 */
    uint16_t yg;                /* 601 * g  >> 2 */
    uint16_t yb;                /* 116 * rb >> 2 */
};

/* gamma curves, indexed by (raw value >> shift) */
struct mlp_lut
{
    int bpp;
    int black;
    int white;
    int shift;
    struct mlp_entry e[MLP_LUT_SIZE];
};

/* where to find the two pixels of one RGGB cell column in a row */
struct mlp_col
{
    uint16_t word;              /* 16-bit word index of the first pixel (R or G) */
    uint8_t  sh0;               /* shift of the first pixel in the 32-bit window */
    uint8_t  sh1;               /* shift of the second pixel in its window */
    uint16_t word1;             /* word index of the second pixel */
    uint16_t valid;
};

static inline int mlp_clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* returns 1 when the curves were rebuilt */
static int mlp_lut_update(struct mlp_lut *lut, int bpp, int black, int white,
                          float (*log2_fn)(float))
{
    if (lut->bpp == bpp && lut->black == black && lut->white == white)
    {
        return 0;
    }

    lut->bpp = bpp;
    lut->black = black;
    lut->white = white;
    lut->shift = bpp > MLP_LUT_BITS ? bpp - MLP_LUT_BITS : 0;

    int range = white - black;
    if (range < 16)
    {
        range = 16;
    }
    float log_range = log2_fn((float) range);

    for (int i = 0; i < MLP_LUT_SIZE; i++)
    {
        /* middle of the bucket this index stands for */
        int v = (i << lut->shift) + ((1 << lut->shift) >> 1);
        int d = v - black;
        if (d <= 0)
        {
            lut->e[i].rb = 0;
            lut->e[i].g = 0;
            lut->e[i].yr = 0;
            lut->e[i].yg = 0;
            lut->e[i].yb = 0;
            continue;
        }

        /* EV below the white level, as raw_to_ev() */
        float ev = log2_fn((float) d) - log_range;

        /* same mapping as raw_preview_color_work: 10 EV shown, gamma 2 */
        float frb = ev + 11.0f;
        float fg  = ev + 10.0f;
        frb = frb < 0 ? 0 : frb > 10 ? 10 : frb;
        fg  = fg  < 0 ? 0 : fg  > 10 ? 10 : fg;
        int g_rb = (int)(frb * 255.0f / 10.0f);
        int g_g  = (int)(fg  * 255.0f / 10.0f);
        uint8_t rb = (uint8_t) mlp_clamp(g_rb * g_rb / 255, 0, 255);
        uint8_t g  = (uint8_t) mlp_clamp(g_g  * g_g  / 255, 0, 255);
        lut->e[i].rb = rb;
        lut->e[i].g  = g;
        lut->e[i].yr = (uint16_t) ((306 * rb) >> 2);
        lut->e[i].yg = (uint16_t) ((601 * g)  >> 2);
        lut->e[i].yb = (uint16_t) ((116 * rb) >> 2);
    }

    return 1;
}

/* one pixel from a packed row; row is the row start as 16-bit words */
static inline uint32_t mlp_px_packed(const uint16_t *row, uint32_t word, uint32_t sh, uint32_t mask)
{
    uint32_t win = ((uint32_t) row[word] << 16) | row[word + 1];
    return (win >> sh) & mask;
}

/*
 * Column table for one display line: for every UYVY word (display pixels
 * 2k and 2k+1) the RGGB cell starting at raw column xr (even).
 * raw_x[k] < 0 or > xres - 2 means "outside the picture" (black).
 */
static void mlp_cols_build(struct mlp_col *cols, const int *raw_x, int count, int xres, int bpp)
{
    for (int k = 0; k < count; k++)
    {
        int xr = raw_x[k];
        struct mlp_col *c = &cols[k];
        if (xr < 0 || xr > xres - 2)
        {
            c->valid = 0;
            c->word = c->word1 = 0;
            c->sh0 = c->sh1 = 0;
            continue;
        }
        xr &= ~1;
        c->valid = 1;
        if (bpp == 16)
        {
            c->word = (uint16_t) xr;
            c->word1 = (uint16_t)(xr + 1);
            c->sh0 = c->sh1 = 0;
        }
        else
        {
            uint32_t b0 = (uint32_t) xr * bpp;
            uint32_t b1 = (uint32_t)(xr + 1) * bpp;
            c->word  = (uint16_t)(b0 >> 4);
            c->word1 = (uint16_t)(b1 >> 4);
            c->sh0 = (uint8_t)(32 - (b0 & 15) - bpp);
            c->sh1 = (uint8_t)(32 - (b1 & 15) - bpp);
        }
    }
}

/* Rec.601 like the core's rgb2yuv422(); U and V signed (DIGIC 4/5 packing) */
static inline uint32_t mlp_uyvy(int r, int g, int b)
{
    int y = (306 * r + 601 * g + 116 * b) >> 10;
    int u = (-172 * r - 337 * g + 509 * b) >> 10;
    int v = (509 * r - 427 * g - 82 * b) >> 10;
    return ((uint32_t) u & 0xFF) | ((uint32_t) y << 8) | (((uint32_t) v & 0xFF) << 16) | ((uint32_t) y << 24);
}

static inline uint32_t mlp_gray(int y)
{
    /* U = V = 0 */
    return ((uint32_t) y << 8) | ((uint32_t) y << 24);
}

/*
 * Render one display line.
 *   src_row0/src_row1: raw rows yr (R G R G ...) and yr+1 (G B G B ...)
 *   dst: count UYVY words
 *   gray: 1 = only the green of the first row (quality "gray, fast")
 */
static void mlp_render_line(uint32_t *dst, const uint16_t *src_row0, const uint16_t *src_row1,
                            const struct mlp_col *cols, int count, int bpp,
                            const struct mlp_lut *lut, int gray)
{
    const int shift = lut->shift;
    const struct mlp_entry *e = lut->e;

    /* CPU-path tuning for the 70D port: keep the per-frame inner loop free of
     * the loop-invariant gray test.  The old code tested it for every output
     * word.  A separate gray loop is identical in output and costs less on
     * the ARMv5TE module target. */
    if (gray)
    {
        if (bpp == 16)
        {
            for (int k = 0; k < count; k++)
            {
                const struct mlp_col *c = &cols[k];
                dst[k] = c->valid ? mlp_gray(e[src_row0[c->word1] >> shift].g) : 0;
            }
            return;
        }
        const uint32_t mask = (1u << bpp) - 1;
        for (int k = 0; k < count; k++)
        {
            const struct mlp_col *c = &cols[k];
            if (!c->valid)
            {
                dst[k] = 0;
                continue;
            }
            uint32_t g1 = mlp_px_packed(src_row0, c->word1, c->sh1, mask);
            dst[k] = mlp_gray(e[g1 >> shift].g);
        }
        return;
    }

    if (bpp == 16)
    {
        for (int k = 0; k < count; k++)
        {
            const struct mlp_col *c = &cols[k];
            if (!c->valid)
            {
                dst[k] = 0;
                continue;
            }
            int r  = src_row0[c->word];
            int g1 = src_row0[c->word1];
            int g2 = src_row1[c->word];
            int b  = src_row1[c->word1];
            dst[k] = mlp_uyvy(e[r >> shift].rb, e[((g1 + g2) >> 1) >> shift].g, e[b >> shift].rb);
        }
        return;
    }

    const uint32_t mask = (1u << bpp) - 1;
    for (int k = 0; k < count; k++)
    {
        const struct mlp_col *c = &cols[k];
        if (!c->valid)
        {
            dst[k] = 0;
            continue;
        }
        uint32_t r  = mlp_px_packed(src_row0, c->word,  c->sh0, mask);
        uint32_t g1 = mlp_px_packed(src_row0, c->word1, c->sh1, mask);
        uint32_t g2 = mlp_px_packed(src_row1, c->word,  c->sh0, mask);
        uint32_t b  = mlp_px_packed(src_row1, c->word1, c->sh1, mask);
        dst[k] = mlp_uyvy(e[r >> shift].rb, e[((g1 + g2) >> 1) >> shift].g, e[b >> shift].rb);
    }
}

/*
 * 16-bit colour fast path (70D): the raw rows are read as aligned 32-bit
 * pairs (R,G) and (G,B), and the LUT entry holds the gamma value and its Y
 * contribution.  U/V are derived from (B-Y) and (R-Y), with Y kept at 10-bit
 * precision for the subtract; against the original integer formulas the
 * error is at most 3 LSB (see the host test).
 *
 * Only valid columns, an even xRes and aligned rows may use this.
 */
static inline uint32_t mlp_px16_fast(const uint16_t *row0, const uint16_t *row1,
                                     const struct mlp_col *c, const struct mlp_entry *e,
                                     int k577, int k730)
{
    const int shift = 16 - MLP_LUT_BITS;
    uint32_t w = c->word;
    uint32_t rg = *(const uint32_t *)(row0 + w);
    uint32_t gb = *(const uint32_t *)(row1 + w);
    unsigned ri = (rg & 0xFFFFu) >> shift;
    unsigned gi = (((rg >> 16) + (gb & 0xFFFFu)) >> 1) >> shift;
    unsigned bi = (gb >> 16) >> shift;
    const struct mlp_entry *er = &e[ri];
    const struct mlp_entry *eg = &e[gi];
    const struct mlp_entry *eb = &e[bi];
    int r = er->rb;
    int b = eb->rb;
    unsigned y10 = ((unsigned) er->yr + eg->yg + eb->yb) << 2;
    int y = y10 >> 10;
    int u = (((b << 10) - (int) y10) * k577) >> 20;
    int v = (((r << 10) - (int) y10) * k730) >> 20;
    return ((uint32_t) u & 0xFF) | ((uint32_t) y << 8) |
           (((uint32_t) v & 0xFF) << 16) | ((uint32_t) y << 24);
}

static void mlp_render_line16_fast(uint32_t *dst, const uint16_t *row0, const uint16_t *row1,
                                   const struct mlp_col *cols, int count, const struct mlp_lut *lut)
{
    const struct mlp_entry *e = lut->e;
    int k577 = 577, k730 = 730;
#ifdef __arm__
    /* Keep GCC from replacing these by four-instruction shift/add chains. */
    asm volatile("" : "+r"(k577), "+r"(k730));
#endif
    for (int k = 0; k < count; k++)
        dst[k] = mlp_px16_fast(row0, row1, &cols[k], e, k577, k730);
}

/* half horizontal resolution: one colour cell for two UYVY words */
static void mlp_render_line16_fast_dup(uint32_t *dst, const uint16_t *row0, const uint16_t *row1,
                                       const struct mlp_col *cols, int half_count, const struct mlp_lut *lut)
{
    const struct mlp_entry *e = lut->e;
    int k577 = 577, k730 = 730;
#ifdef __arm__
    asm volatile("" : "+r"(k577), "+r"(k730));
#endif
    for (int k = 0; k < half_count; k++)
    {
        uint32_t v = mlp_px16_fast(row0, row1, &cols[2 * k], e, k577, k730);
        dst[2 * k] = v;
        dst[2 * k + 1] = v;
    }
}

/* bytes per raw row */
static inline uint32_t mlp_row_bytes(int xres, int bpp)
{
    return (uint32_t) xres * bpp / 8;
}

#endif /* _mlp_render_h_ */

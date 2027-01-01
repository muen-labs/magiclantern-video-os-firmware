/*
 * Prototype backend for Canon EOS 70D 1.1.2 TwoInTwoOutJpegPath (TTJ).
 *
 * Self-contained 4-call sequence decoded statically from ROM1.BIN:
 *   1. 0xFF3729BC(NULL, args, 0)         pure default struct fill (no HW access)
 *   2. Populate frame dimensions & uncacheable buffer pointers in args (0xA8 B)
 *   3. lock = 0xFF42CE00(args)           create engine resource lock entry
 *   4. r    = 0xFF42DC04(lock, args, &n) lock -> configure/start -> wait
 *   5. 0xFF42CE30(lock)                  release lock entry
 *
 * Output WR2 uses EDMAC 0x14 (20), the same YUV422 output channel as EOS M / 700D.
 * Prototype only: NOT enabled by default and fingerprint-guarded before any call.
 */

#ifndef _mlp_ttj_70d_h_
#define _mlp_ttj_70d_h_

#define MLPT_ARGS_WORDS     42      /* 0xA8 bytes */
#define MLPT_ARGS_BYTES     (MLPT_ARGS_WORDS * 4)

#define MLPT_FILL_ARGS      0xFF3729BC
#define MLPT_CREATE_LOCK    0xFF42CE00
#define MLPT_FREE_LOCK      0xFF42CE30
#define MLPT_RUN_WRAP       0xFF42DC04
#define MLPT_LOCK           0xFF42DBB8
#define MLPT_START          0xFF42D518
#define MLPT_WAIT           0xFF42D240

/* RAM tables copied from ROM at boot (verified in 0xFF3729BC) */
#define MLPT_RES_LIST_RAM   0x00096A80
#define MLPT_RES_COUNT      62
#define MLPT_LIST0_RAM      0x00096B78
#define MLPT_LIST2_RAM      0x000972F0
#define MLPT_LIST3_RAM      0x000973A8
#define MLPT_LIST4_RAM      0x00097430

/* EDMAC channels initialized by 0xFF3729BC */
#define MLPT_CH_RD1         10      /* 0x0A */
#define MLPT_CH_RD2         26      /* 0x1A */
#define MLPT_CH_WR1_JPEG    21      /* 0x15 */
#define MLPT_CH_WR2_YUV     20      /* 0x14 (same as EOS M / 700D) */

static const struct mlpe_fp_entry mlpt_fp_70d[] = {
    { MLPT_FILL_ARGS,   0xE59F0104, 0xA49165C3 },
    { MLPT_CREATE_LOCK, 0xE92D4010, 0xBE376A41 },
    { MLPT_FREE_LOCK,   0xE92D4010, 0x581C6AFF },
    { MLPT_RUN_WRAP,    0xE92D43FE, 0xFCD6AB75 },
    { MLPT_LOCK,        0xE92D403E, 0x7CA81DD4 },
    { MLPT_START,       0xE92D41F0, 0x2B43F2ED },
    { MLPT_WAIT,        0xE92D403E, 0xFB21FF29 },
};

struct mlpt_state
{
    int ok;                 /* 1 = verified & usable, -1 = disabled */
    uint32_t last_us;       /* duration of last run */
    int last_err;           /* return code from TTJ_RUN_WRAP */
    uint32_t last_out_size; /* *out_size written by TTJ_RUN_WRAP */
};

static struct mlpt_state mlpt;

static int mlpt_init(void)
{
    if (mlpt.ok)
        return mlpt.ok > 0;
    if (!is_camera("70D", "1.1.2"))
    {
        mlpt.ok = -1;
        return 0;
    }
    for (uint32_t i = 0; i < COUNT(mlpt_fp_70d); i++)
    {
        const struct mlpe_fp_entry *e = &mlpt_fp_70d[i];
        if (MEM(e->addr) != e->instr || mlpe_fnv((void *) e->addr, 64) != e->fnv)
        {
            mlpt.ok = -1;
            return 0;
        }
    }
    /* Sanity-check boot-initialized RAM tables */
    if (!MEM(MLPT_RES_LIST_RAM) || !MEM(MLPT_LIST0_RAM))
    {
        mlpt.ok = -1;
        return 0;
    }
    mlpt.ok = 1;
    return 1;
}

static void mlpt_fill_args(uint32_t args[MLPT_ARGS_WORDS], int w, int h,
                           void *rd1_buf, void *wr1_buf, void *wr2_buf)
{
    memset(args, 0, MLPT_ARGS_BYTES);
    ((void (*)(void *, uint32_t *, int)) MLPT_FILL_ARGS)(NULL, args, 0);

    uint8_t *b = (uint8_t *) args;
    /* +0x3A / +0x3C (u16): width / height params */
    *(uint16_t *)(b + 0x3A) = (uint16_t) w;
    *(uint16_t *)(b + 0x3C) = (uint16_t) h;
    /* +0x44 (u8): mode = 8 (as set by lvcdevStartDev) */
    b[0x44] = 8;

    /* RD1 (+0x48..+0x5C): word 4 = input address */
    if (rd1_buf)
        args[0x58 / 4] = (uint32_t) UNCACHEABLE(rd1_buf);
    /* WR1 (+0x78..+0x8C): JPEG PackMem suite handle; 0 skips WR1 cleanly (0xFF42D868) */
    args[0x88 / 4] = wr1_buf ? (uint32_t) wr1_buf : 0;
    /* WR2 (+0x90..+0xA4): word 4 = YUV422 linear buffer (EDMAC 0x14, no PackMem) */
    if (wr2_buf)
        args[0xA0 / 4] = (uint32_t) UNCACHEABLE(wr2_buf);
}

static int mlpt_run_once(uint32_t args[MLPT_ARGS_WORDS], uint32_t *out_size)
{
    if (!mlpt_init())
        return -1;
    void *(*create_lock)(uint32_t *) = (void *) MLPT_CREATE_LOCK;
    int (*run_wrap)(void *, uint32_t *, uint32_t *) = (void *) MLPT_RUN_WRAP;
    void (*free_lock)(void *) = (void *) MLPT_FREE_LOCK;

    void *lock = create_lock(args);
    if (!lock)
    {
        mlpt.last_err = -2;
        return -2;
    }

    uint32_t n = 0;
    uint64_t t0 = get_us_clock();
    int r = run_wrap(lock, args, &n);
    mlpt.last_us = (uint32_t)(get_us_clock() - t0);
    free_lock(lock);

    mlpt.last_err = r;
    mlpt.last_out_size = n;
    if (out_size)
        *out_size = n;
    return r;
}

#endif

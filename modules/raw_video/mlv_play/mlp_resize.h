/*
 * MLP5: YUV422 resize on Canon's resizer (EOS M 2.0.2 only).
 *
 * Canon's ResizeYuv driver (driver state at 0x555F0, set up at boot by sasInit
 * -> FF360CA4 -> FF4332D4 with the resource list FF925E2C, 23 entries) has a
 * synchronous entry point FF43334C that the still pipeline uses (sasResize,
 * Ta10 resize). It takes 11 words:
 *   0 source address, 1 source line width (pixels), 2 source width, 3 source height,
 *   4 destination address, 5 destination line width (pixels), 6 width, 7 height,
 *   8, 9 aspect correction (0: none), 10 flag (0)
 * It computes the rates per axis (FF4335B4: pre-reduction 1/2..1/16 plus an
 * n/m fraction, m and n up to 1023, trimming the input a little if needed),
 * centres the result in the destination rectangle, then
 *   SetParameterResizeYuv (FF4324A4, locks the engine resources)
 *   -> RequestResizeYuv (FF432D80) -> waits up to 2 s -> FF433114 (release).
 * Lines wider than the resizer's line buffer are split by the driver
 * (ConvertParameterOfInputAndOutput, FF431D94).
 *
 * SetParameterResizeYuv waits for the resource lock without a timeout, so the
 * same resources are locked and released here first with a 100 ms timeout:
 * if they are held by something else the CPU copy is used instead of hanging.
 *
 * Generated with Anthropic Claude (see LLM_POLICY.md). GPL-2.0-or-later.
 */

#ifndef _mlp_resize_h_
#define _mlp_resize_h_

#define MLPR_DRV        0x555F0
#define MLPR_SYNC       0xFF43334C
#define MLPR_ASYNC_LOCK 0xFF2C60F0
#define MLPR_UNLOCK     0xFF2C5EB4
#define MLPR_RES_LIST   0xFF925E2C
#define MLPR_RES_COUNT  23

/* EOS M 2.0.2 */
static const struct mlpe_fp_entry mlpr_fp_eosm[] = {
    { MLPR_SYNC,       0xE92D40F0, 0xD1A9FBBF },
    { 0xFF4324A4,      0xE92D40F8, 0x01FBB628 },   /* SetParameterResizeYuv */
    { 0xFF432D80,      0xE92D40F8, 0xF0F414C5 },   /* RequestResizeYuv */
    { 0xFF433114,      0xE92D4038, 0xE05A5961 },   /* finish / release */
    { MLPR_ASYNC_LOCK, 0xE92D41FC, 0x7F6CECA1 },
    { MLPR_UNLOCK,     0xE92D47FC, 0xB2A5177B },
    { 0xFF2C5848,      0xE92D47F0, 0xA084D703 },   /* CreateResLockEntry */
};

/* Canon EOS 700D 1.1.5 */
static const struct mlpe_fp_entry mlpr_fp_700d[] = {
    { 0xFF42EC58,      0xE92D40F0, 0xD1A9FBBF },   /* ResizeYuv sync entry */
    { 0xFF42DDB0,      0xE92D40F8, 0xF07B55B2 },   /* SetParameterResizeYuv */
    { 0xFF42E68C,      0xE92D40F8, 0x3E0B2138 },   /* RequestResizeYuv */
    { 0xFF42EA20,      0xE92D4038, 0x943627EE },   /* finish / release */
    { 0xFF2C7440,      0xE92D41FC, 0x0D6040BC },   /* resource lock (async) */
    { 0xFF2C7208,      0xE92D47FC, 0x57134273 },   /* UnLockEngineResources */
    { 0xFF2C6B9C,      0xE92D47F0, 0x9FDE9109 },   /* CreateResLockEntry */
};

/* Canon EOS 70D 1.1.2 */
static const struct mlpe_fp_entry mlpr_fp_70d[] = {
    { 0xFF435428,      0xE92D40F0, 0xD1A9FBBF },   /* ResizeYuv sync entry */
    { 0xFF434580,      0xE92D40F8, 0x904DCCCF },   /* SetParameterResizeYuv */
    { 0xFF434E5C,      0xE92D40F8, 0x1DCC9BA8 },   /* RequestResizeYuv */
    { 0xFF4351F0,      0xE92D4038, 0x74ED0CF8 },   /* finish / release */
    { 0xFF2C0D38,      0xE92D41FC, 0x562CB6BD },   /* resource lock (async) */
    { 0xFF2C0B00,      0xE92D47FC, 0x27548E69 },   /* UnLockEngineResources */
    { 0xFF2C049C,      0xE92D47F0, 0xF65FD0B7 },   /* CreateResLockEntry */
};

struct mlpr_cam_profile
{
    uint32_t drv;
    uint32_t sync;
    uint32_t async_lock;
    uint32_t unlock;
    uint32_t res_list;
    uint32_t res_count;
    uint32_t res_list_fnv;
    const struct mlpe_fp_entry *fp;
    uint32_t fp_count;
};

static const struct mlpr_cam_profile mlpr_cam_eosm =
{
    .drv = MLPR_DRV, .sync = MLPR_SYNC, .async_lock = MLPR_ASYNC_LOCK,
    .unlock = MLPR_UNLOCK, .res_list = MLPR_RES_LIST, .res_count = MLPR_RES_COUNT,
    .res_list_fnv = 0x6942C6BB,
    .fp = mlpr_fp_eosm, .fp_count = COUNT(mlpr_fp_eosm),
};

static const struct mlpr_cam_profile mlpr_cam_700d =
{
    .drv = 0x3A11C, .sync = 0xFF42EC58, .async_lock = 0xFF2C7440,
    .unlock = 0xFF2C7208, .res_list = 0xFF9001F0, .res_count = 23,
    .res_list_fnv = 0x6942C6BB,
    .fp = mlpr_fp_700d, .fp_count = COUNT(mlpr_fp_700d),
};

static const struct mlpr_cam_profile mlpr_cam_70d =
{
    .drv = 0x9C83C, .sync = 0xFF435428, .async_lock = 0xFF2C0D38,
    .unlock = 0xFF2C0B00, .res_list = 0xFFBE0B90, .res_count = 25,
    .res_list_fnv = 0x80D8DC4E,
    .fp = mlpr_fp_70d, .fp_count = COUNT(mlpr_fp_70d),
};

static const struct mlpr_cam_profile *mlpr_cam = NULL;

struct mlpr_state
{
    int ok;                 /* 1 = usable, -1 = disabled */
    void *entry;
    struct semaphore *sem;
    int pending;            /* a lock request that timed out and may still be granted */
};

static struct mlpr_state mlpr;

static void mlpr_disable(void)
{
    mlpr.ok = -1;
}

static void mlpr_lock_cbr(int arg)
{
    give_semaphore(mlpr.sem);
}

static int mlpr_init(void)
{
    if (mlpr.ok) return mlpr.ok > 0;
    if (mlpr.pending)
    {
        /* an old lock request: release it if it was granted meanwhile */
        if (take_semaphore(mlpr.sem, 10) != 0) { mlpr_disable(); return 0; }
        ((int (*)(void *)) mlpr_cam->unlock)(mlpr.entry);
        mlpr.pending = 0;
    }
    if (is_camera("EOSM", "2.0.2")) mlpr_cam = &mlpr_cam_eosm;
    else if (is_camera("700D", "1.1.5")) mlpr_cam = &mlpr_cam_700d;
    else if (is_camera("70D", "1.1.2")) mlpr_cam = &mlpr_cam_70d;
    else mlpr_cam = NULL;
    if (!mlpr_cam) { mlpr_disable(); return 0; }
    for (uint32_t i = 0; i < mlpr_cam->fp_count; i++)
    {
        const struct mlpe_fp_entry *e = &mlpr_cam->fp[i];
        if (MEM(e->addr) != e->instr || mlpe_fnv((void *) e->addr, 64) != e->fnv)
        {
            mlpr_disable();
            return 0;
        }
    }
    if (mlpe_fnv((void *) mlpr_cam->res_list, mlpr_cam->res_count * 4) != mlpr_cam->res_list_fnv)
    {
        mlpr_disable();
        return 0;
    }
    /* set up at boot: semaphores Resize1/Resize2 and the driver's lock entry */
    if (!MEM(mlpr_cam->drv + 36) || !MEM(mlpr_cam->drv + 40) || !MEM(mlpr_cam->drv + 108))
    {
        mlpr_disable();
        return 0;
    }
    if (!mlpr.sem) mlpr.sem = create_named_semaphore("mlp_rsz", 0);
    if (!mlpr.entry) mlpr.entry = CreateResLockEntry((uint32_t *) mlpr_cam->res_list, mlpr_cam->res_count);
    if (!mlpr.sem || !mlpr.entry) { mlpr_disable(); return 0; }
    mlpr.ok = 1;
    return 1;
}

/* lock and release the resizer's resources; 0 if they stay busy */
static int mlpr_resources_free(void)
{
    if (!mlpr_cam) return 0;
    int (*alock)(void *, void (*)(int), int) = (void *) mlpr_cam->async_lock;
    int (*unlock)(void *) = (void *) mlpr_cam->unlock;
    if (alock(mlpr.entry, mlpr_lock_cbr, 0) & 1)
    {
        return 0;
    }
    if (take_semaphore(mlpr.sem, 100) != 0)
    {
        /* still queued: released in mlpr_shutdown if it was granted later */
        mlpr.pending = 1;
        return 0;
    }
    unlock(mlpr.entry);
    return 1;
}

/* YUV422 (UYVY) src rectangle -> dst rectangle; addresses as the CPU sees them.
 * Returns 1 when the resizer wrote the picture. */
static int mlpr_resize(void *src, int src_line_px, int sw, int sh, void *dst, int dst_line_px, int dw, int dh)
{
    if (!mlpr_init()) return 0;
    int state = MEM(mlpr_cam->drv + 12);
    if (state == 3 || state == 4)
    {
        /* aborted by someone; the driver refuses new jobs in this state */
        return 0;
    }
    if (!mlpr_resources_free())
    {
        if (mlpr.pending) mlpr_disable();
        return 0;
    }

    uint32_t p[11] = {
        (uint32_t) UNCACHEABLE(src), src_line_px, sw, sh,
        (uint32_t) UNCACHEABLE(dst), dst_line_px, dw, dh,
        0, 0, 0,
    };
    uint64_t t0 = get_us_clock();
    int r = ((int (*)(uint32_t *)) mlpr_cam->sync)(p);
    uint32_t t = (uint32_t)(get_us_clock() - t0);
    if (r)
    {
        /* rate calculation refused this geometry */
        return 0;
    }
    if (t > 1500000)
    {
        /* waited the full 2 s: nothing came out */
        mlpr_disable();
        return 0;
    }
    return 1;
}

static void mlpr_shutdown(void)
{
    if (mlpr.pending && mlpr.entry && mlpr.sem && mlpr_cam)
    {
        if (take_semaphore(mlpr.sem, 50) == 0)
        {
            ((int (*)(void *)) mlpr_cam->unlock)(mlpr.entry);
            mlpr.pending = 0;
        }
    }
    mlpr.ok = 0;      /* retried on the next clip, also after a failure */
}

#endif

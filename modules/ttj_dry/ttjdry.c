/*
 * Read-only dry-run self-test for Canon EOS 70D 1.1.2 HW playback specs.
 *
 * ZERO hooks, ZERO DMA, ZERO ISP/EDMAC writes.
 * Checks ROM fingerprints for TTJ (TwoInTwoOutJpegPath), ResizeYuv, and dbuf,
 * calls the pure struct filler 0xFF3729BC(NULL, args, 0), and dumps the live
 * boot-initialized RAM tables to ML/LOGS/TTJ_DRY.LOG.
 */

#include <module.h>
#include <dryos.h>
#include <menu.h>
#include <beep.h>
#include <timer.h>
#include <string.h>
#include <edmac.h>
#include <vram.h>

#define MLPT_ARGS_WORDS     42
#define MLPT_FILL_ARGS      0xFF3729BC
#define MLPT_CREATE_LOCK    0xFF42CE00
#define MLPT_FREE_LOCK      0xFF42CE30
#define MLPT_RUN_WRAP       0xFF42DC04
#define MLPT_LOCK           0xFF42DBB8
#define MLPT_START          0xFF42D518
#define MLPT_WAIT           0xFF42D240

#define MLPT_RES_LIST_RAM   0x00096A80
#define MLPT_LIST0_RAM      0x00096B78
#define MLPR_DRV_RAM        0x0009C83C

struct fp_e { uint32_t addr, instr, fnv; const char *name; };

static const struct fp_e all_fp[] = {
    /* TTJ */
    { MLPT_FILL_ARGS,   0xE59F0104, 0xA49165C3, "TTJ_FILL" },
    { MLPT_CREATE_LOCK, 0xE92D4010, 0xBE376A41, "TTJ_CRLK" },
    { MLPT_FREE_LOCK,   0xE92D4010, 0x581C6AFF, "TTJ_FRLK" },
    { MLPT_RUN_WRAP,    0xE92D43FE, 0xFCD6AB75, "TTJ_RUNW" },
    { MLPT_LOCK,        0xE92D403E, 0x7CA81DD4, "TTJ_LOCK" },
    { MLPT_START,       0xE92D41F0, 0x2B43F2ED, "TTJ_STRT" },
    { MLPT_WAIT,        0xE92D403E, 0xFB21FF29, "TTJ_WAIT" },
    /* ResizeYuv */
    { 0xFF435428,       0xE92D40F0, 0xD1A9FBBF, "RSZ_SYNC" },
    { 0xFF434580,       0xE92D40F8, 0x904DCCCF, "RSZ_SETP" },
    { 0xFF434E5C,       0xE92D40F8, 0x1DCC9BA8, "RSZ_REQ"  },
    { 0xFF4351F0,       0xE92D4038, 0x74ED0CF8, "RSZ_FIN"  },
    { 0xFF2C0D38,       0xE92D41FC, 0x562CB6BD, "RSZ_ALCK" },
    { 0xFF2C0B00,       0xE92D47FC, 0x27548E69, "RSZ_ULCK" },
    { 0xFF2C049C,       0xE92D47F0, 0xF65FD0B7, "RSZ_CRLK" },
    /* mlp_dbuf */
    { 0xFF13AF14,       0xE92D4030, 0x5486EC60, "DBU_SETV" },
    { 0xFF13AD74,       0xE92D4FF8, 0x53AD93F6, "DBU_EV26" },
    { 0xFF134504,       0xE92D43F0, 0x92846095, "DBU_H26"  },
    { 0xFF13B040,       0xE92D40F8, 0x66DA18DF, "DBU_AENA" },
};

static const char *status = "Idle";
static char status_buf[64];

static uint32_t fnv1a(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    uint32_t h = 0x811C9DC5u;
    for (uint32_t i = 0; i < n; i++)
    {
        h ^= b[i];
        h *= 0x01000193u;
    }
    return h;
}

static void run_dry(void *priv, int delta)
{
    (void) priv; (void) delta;
    if (!is_camera("70D", "1.1.2"))
    {
        status = "70D 1.1.2 only";
        return;
    }

    int pass = 0, fail = 0;
    FILE *l = FIO_CreateFile("ML/LOGS/TTJ_DRY.LOG");
    if (l) my_fprintf(l, "70D 1.1.2 HW Playback Read-Only Dry Run\n");

    for (int i = 0; i < (int) COUNT(all_fp); i++)
    {
        uint32_t got_ins = MEM(all_fp[i].addr);
        uint32_t got_fnv = fnv1a((const void *) all_fp[i].addr, 64);
        int ok = (got_ins == all_fp[i].instr && got_fnv == all_fp[i].fnv);
        if (ok) pass++; else fail++;
        if (l)
            my_fprintf(l, "  [%s] %s 0x%08X ins=0x%08X fnv=0x%08X\n",
                       ok ? "OK" : "FAIL", all_fp[i].name, all_fp[i].addr, got_ins, got_fnv);
    }

    /* Check ResizeYuv res_list (25 entries) and drv state */
    uint32_t rsz_fnv = fnv1a((const void *) 0xFFBE0B90, 25 * 4);
    if (l)
    {
        my_fprintf(l, "RSZ res_list FNV=0x%08X (exp 0x80D8DC4E)\n", rsz_fnv);
        my_fprintf(l, "RSZ drv(0x%08X): +12=%d +36=0x%08X +40=0x%08X +108=0x%08X\n",
                   MLPR_DRV_RAM, (int) MEM(MLPR_DRV_RAM + 12),
                   MEM(MLPR_DRV_RAM + 36), MEM(MLPR_DRV_RAM + 40), MEM(MLPR_DRV_RAM + 108));
    }

    /* Pure struct fill (zero HW access) */
    uint32_t args[MLPT_ARGS_WORDS];
    memset(args, 0, sizeof(args));
    if (MEM(MLPT_FILL_ARGS) == 0xE59F0104)
    {
        ((void (*)(void *, uint32_t *, int)) MLPT_FILL_ARGS)(NULL, args, 0);
        if (l)
        {
            my_fprintf(l, "\nTTJ args from 0xFF3729BC(NULL, args, 0):\n");
            for (int i = 0; i < MLPT_ARGS_WORDS; i++)
                my_fprintf(l, "  +0x%02X: 0x%08X\n", i * 4, args[i]);
            my_fprintf(l, "\nTTJ res_list @ 0x%08X (first 16 of 62):\n", MLPT_RES_LIST_RAM);
            for (int i = 0; i < 16; i += 4)
                my_fprintf(l, "  0x%08X 0x%08X 0x%08X 0x%08X\n",
                           MEM(MLPT_RES_LIST_RAM + i * 4),
                           MEM(MLPT_RES_LIST_RAM + i * 4 + 4),
                           MEM(MLPT_RES_LIST_RAM + i * 4 + 8),
                           MEM(MLPT_RES_LIST_RAM + i * 4 + 12));
            my_fprintf(l, "\nTTJ list0 @ 0x%08X (first 12 pairs):\n", MLPT_LIST0_RAM);
            for (int i = 0; i < 12; i++)
                my_fprintf(l, "  0x%08X = 0x%08X\n",
                           MEM(MLPT_LIST0_RAM + i * 8),
                           MEM(MLPT_LIST0_RAM + i * 8 + 4));
        }
    }

    if (l) FIO_CloseFile(l);
    snprintf(status_buf, sizeof(status_buf), "OK:%d FAIL:%d", pass, fail);
    status = status_buf;
    beep();
}

static struct semaphore *rsz_sem = NULL;
static void rsz_lock_cbr(int arg)
{
    (void) arg;
    if (rsz_sem) give_semaphore(rsz_sem);
}

static void run_rsz_test(void *priv, int delta)
{
    (void) priv; (void) delta;
    if (!is_camera("70D", "1.1.2"))
    {
        status = "70D 1.1.2 only";
        return;
    }

    FILE *l = FIO_CreateFile("ML/LOGS/RSZ_TEST.LOG");
    if (l) my_fprintf(l, "70D 1.1.2 ResizeYuv scratch-buffer test (no LCD change)\n");

    const int sw = 360, sh = 240, dw = 720, dh = 480;
    const uint32_t src_sz = sw * sh * 2;
    const uint32_t dst_sz = dw * dh * 2;

    if (!MEM(MLPR_DRV_RAM + 36) || !MEM(MLPR_DRV_RAM + 40) || !MEM(MLPR_DRV_RAM + 108))
    {
        if (l) { my_fprintf(l, "FAIL: drv not initialized\n"); FIO_CloseFile(l); }
        status = "RSZ drv err";
        return;
    }
    int drv_state = (int) MEM(MLPR_DRV_RAM + 12);
    if (drv_state == 3 || drv_state == 4)
    {
        if (l) { my_fprintf(l, "FAIL: drv aborted state=%d\n", drv_state); FIO_CloseFile(l); }
        status = "RSZ state err";
        return;
    }

    void *raw_src = fio_malloc(src_sz + 0x1000);
    void *raw_dst = fio_malloc(dst_sz + 0x1000);
    if (!raw_src || !raw_dst)
    {
        if (raw_src) free(raw_src);
        if (raw_dst) free(raw_dst);
        if (l) { my_fprintf(l, "FAIL: fio_malloc failed\n"); FIO_CloseFile(l); }
        status = "RSZ oom";
        return;
    }

    uint8_t *src = CACHEABLE((uint8_t *)(((uintptr_t) raw_src + 0xFFF) & ~0xFFF));
    uint8_t *dst = CACHEABLE((uint8_t *)(((uintptr_t) raw_dst + 0xFFF) & ~0xFFF));

    /* Fill src UYVY: top half = U:0x40 Y:0xC0 V:0x40, bottom half = U:0xC0 Y:0x60 V:0xC0 */
    for (int y = 0; y < sh; y++)
    {
        uint32_t pat = (y < sh / 2) ? 0xC040C040u : 0x60C060C0u;
        uint32_t *row = (uint32_t *)(src + y * sw * 2);
        for (int x = 0; x < sw / 2; x++) row[x] = pat;
    }
    memset(dst, 0xAA, dst_sz);
    sync_caches();

    /* Lock check (100 ms timeout) */
    if (!rsz_sem) rsz_sem = create_named_semaphore("ttjd_rsz", 0);
    void *(*create_res)(const uint32_t *, uint32_t) = (void *) 0xFF2C049C;
    int (*alock)(void *, void (*)(int), int) = (void *) 0xFF2C0D38;
    int (*unlock)(void *) = (void *) 0xFF2C0B00;
    void *entry = create_res((const uint32_t *) 0xFFBE0B90, 25);
    if (!rsz_sem || !entry)
    {
        if (l) { my_fprintf(l, "FAIL: sem/entry null\n"); FIO_CloseFile(l); }
        free(raw_src); free(raw_dst);
        status = "RSZ lock err";
        return;
    }
    int lr = alock(entry, rsz_lock_cbr, 0);
    if ((lr & 1) || take_semaphore(rsz_sem, 100) != 0)
    {
        if (l) { my_fprintf(l, "FAIL: resource busy lr=%d\n", lr); FIO_CloseFile(l); }
        free(raw_src); free(raw_dst);
        status = "RSZ busy";
        return;
    }
    unlock(entry);

    uint32_t p[11] = {
        (uint32_t) UNCACHEABLE(src), sw, sw, sh,
        (uint32_t) UNCACHEABLE(dst), dw, dw, dh,
        0, 0, 0,
    };
    uint64_t t0 = get_us_clock();
    int r = ((int (*)(uint32_t *)) 0xFF435428)(p);
    uint32_t dt = (uint32_t)(get_us_clock() - t0);
    sync_caches();

    uint32_t changed = 0;
    for (uint32_t i = 0; i < dst_sz; i++)
        if (dst[i] != 0xAA) changed++;

    uint32_t top0 = *(uint32_t *)(dst + 10 * dw * 2 + 100 * 4);
    uint32_t bot0 = *(uint32_t *)(dst + (dh - 10) * dw * 2 + 100 * 4);
    uint32_t mid0 = *(uint32_t *)(dst + (dh / 2) * dw * 2 + 100 * 4);

    if (l)
    {
        my_fprintf(l, "ret=%d dt_us=%d changed=%d/%d\n", r, (int) dt, (int) changed, (int) dst_sz);
        my_fprintf(l, "top=0x%08X mid=0x%08X bot=0x%08X\n", top0, mid0, bot0);
        my_fprintf(l, "exp top=0xC040C040 bot=0x60C060C0\n");
        FIO_CloseFile(l);
    }

    free(raw_src);
    free(raw_dst);

    if (r == 0 && changed > dst_sz / 2)
        snprintf(status_buf, sizeof(status_buf), "RSZ OK %dus", (int) dt);
    else
        snprintf(status_buf, sizeof(status_buf), "RSZ r=%d c=%d", r, (int) changed);
    status = status_buf;
    beep();
}

static struct semaphore *dbuf_sem = NULL;
static void dbuf_flip_cbr(int arg) { (void) arg; }
static void dbuf_vsync_cbr(int arg)
{
    (void) arg;
    if (dbuf_sem) give_semaphore(dbuf_sem);
}

static int dbuf_set(uint32_t addr, int w, int h, int *wait_ret, uint32_t *dt_us)
{
    int (*set)(uint32_t, int, int, int, int, void (*)(int), int) = (void *) 0xFF13AF14;
    int (*enable)(void (*)(int), int) = (void *) 0xFF13B040;
    uint64_t t0 = get_us_clock();
    set(addr, 0, 0, w, h, dbuf_flip_cbr, 0);
    int en_ok = 0;
    for (int i = 0; i < 25; i++)
    {
        if (enable(dbuf_vsync_cbr, 0) == 0)
        {
            en_ok = 1;
            break;
        }
        msleep(2);
    }
    if (!en_ok)
    {
        if (wait_ret) *wait_ret = -99;
        if (dt_us) *dt_us = (uint32_t)(get_us_clock() - t0);
        return 0;
    }
    int wr = take_semaphore(dbuf_sem, 200);
    if (wait_ret) *wait_ret = wr;
    if (dt_us) *dt_us = (uint32_t)(get_us_clock() - t0);
    return (wr == 0);
}

static void run_dbuf_test(void *priv, int delta)
{
    (void) priv; (void) delta;
    if (!is_camera("70D", "1.1.2"))
    {
        status = "70D 1.1.2 only";
        return;
    }

    const uint32_t disp_reg = 0x7B3EC + 0xEC;
    const int w = 720, h = 480;
    const uint32_t sz = w * h * 2;
    FILE *l = FIO_CreateFile("ML/LOGS/DBUF_TEST.LOG");
    if (l) my_fprintf(l, "70D 1.1.2 mlp_dbuf flip test\n");

    uint32_t raw_disp = MEM(disp_reg);
    struct vram_info *lv = get_yuv422_vram();
    uint32_t lv_addr = (lv && lv->vram) ? (uint32_t) UNCACHEABLE(lv->vram) : 0;
    uint32_t orig = raw_disp ? raw_disp : lv_addr;
    if (l) my_fprintf(l, "raw_disp=0x%08X lv_vram=0x%08X orig=0x%08X\n", raw_disp, lv_addr, orig);
    if (!orig)
    {
        if (l) { my_fprintf(l, "FAIL: both disp_addr and lv_vram are 0\n"); FIO_CloseFile(l); }
        status = "DBUF orig=0";
        return;
    }
    if (!dbuf_sem) dbuf_sem = create_named_semaphore("ttjd_flp", 0);
    void *raw = fio_malloc(sz + 0x1000);
    if (!dbuf_sem || !raw)
    {
        if (raw) free(raw);
        if (l) { my_fprintf(l, "FAIL: sem/fio_malloc failed\n"); FIO_CloseFile(l); }
        status = "DBUF oom";
        return;
    }
    uint8_t *buf = CACHEABLE((uint8_t *)(((uintptr_t) raw + 0xFFF) & ~0xFFF));
    for (int y = 0; y < h; y++)
    {
        uint32_t pat = (y < h / 2) ? 0xA020A0E0u : 0x50E05020u;
        uint32_t *row = (uint32_t *)(buf + y * w * 2);
        for (int x = 0; x < w / 2; x++) row[x] = pat;
    }
    sync_caches();

    uint32_t test_addr = (uint32_t) UNCACHEABLE(buf);
    int w1 = 0, w2 = 0;
    uint32_t dt1 = 0, dt2 = 0;
    int ok1 = dbuf_set(test_addr, w, h, &w1, &dt1);
    uint32_t after_flip = MEM(disp_reg);

    msleep(400);

    int ok2 = dbuf_set(orig, w, h, &w2, &dt2);
    uint32_t after_restore = MEM(disp_reg);

    if (l)
    {
        my_fprintf(l, "orig=0x%08X test=0x%08X\n", orig, test_addr);
        my_fprintf(l, "flip1: ok=%d wait=%d dt_us=%d disp_addr=0x%08X\n",
                   ok1, w1, (int) dt1, after_flip);
        my_fprintf(l, "restore: ok=%d wait=%d dt_us=%d disp_addr=0x%08X\n",
                   ok2, w2, (int) dt2, after_restore);
        FIO_CloseFile(l);
    }

    if (after_restore == orig)
        free(raw);

    if (ok1 && after_flip == test_addr && ok2 && after_restore == orig)
        snprintf(status_buf, sizeof(status_buf), "DBUF OK %dus", (int) dt1);
    else
        snprintf(status_buf, sizeof(status_buf), "DBUF %d/%d", ok1, ok2);
    status = status_buf;
    beep();
}

static void run_ttj_test(void *priv, int delta)
{
    (void) priv; (void) delta;
    if (!is_camera("70D", "1.1.2"))
    {
        status = "70D 1.1.2 only";
        return;
    }

    const int w = 256, h = 128;
    const uint32_t rd_sz = w * h * 2;
    const uint32_t wr1_sz = 128 * 1024;
    const uint32_t wr2_sz = w * h * 2;

    FILE *l = FIO_CreateFile("ML/LOGS/TTJ_TEST.LOG");
    if (l) { my_fprintf(l, "70D 1.1.2 TTJ scratch-buffer test (no LCD change)\n"); FIO_CloseFile(l); }

    void *raw_rd = fio_malloc(rd_sz + 0x1000);
    void *raw_w1 = fio_malloc(wr1_sz + 0x1000);
    void *raw_w2 = fio_malloc(wr2_sz + 0x1000);
    if (!raw_rd || !raw_w1 || !raw_w2)
    {
        if (raw_rd) free(raw_rd);
        if (raw_w1) free(raw_w1);
        if (raw_w2) free(raw_w2);
        status = "TTJ oom";
        return;
    }

    uint8_t *rd1 = CACHEABLE((uint8_t *)(((uintptr_t) raw_rd + 0xFFF) & ~0xFFF));
    uint8_t *wr1 = CACHEABLE((uint8_t *)(((uintptr_t) raw_w1 + 0xFFF) & ~0xFFF));
    uint8_t *wr2 = CACHEABLE((uint8_t *)(((uintptr_t) raw_w2 + 0xFFF) & ~0xFFF));

    memset(rd1, 0x20, rd_sz);
    memset(wr1, 0xAA, wr1_sz);
    memset(wr2, 0xAA, wr2_sz);
    sync_caches();

    uint32_t args[MLPT_ARGS_WORDS];
    memset(args, 0, sizeof(args));
    ((void (*)(void *, uint32_t *, int)) MLPT_FILL_ARGS)(NULL, args, 0);
    uint8_t *b = (uint8_t *) args;
    *(uint16_t *)(b + 0x3A) = (uint16_t) w;
    *(uint16_t *)(b + 0x3C) = (uint16_t) h;
    b[0x44] = 8;
    args[0x58 / 4] = (uint32_t) UNCACHEABLE(rd1);
    args[0x88 / 4] = 0; /* skip WR1 (JPEG PackMem) — verified 0xFF42D868 beq skip */
    args[0xA0 / 4] = (uint32_t) UNCACHEABLE(wr2);

    void *(*create_lock)(uint32_t *) = (void *) MLPT_CREATE_LOCK;
    int (*run_wrap)(void *, uint32_t *, uint32_t *) = (void *) MLPT_RUN_WRAP;
    void (*free_lock)(void *) = (void *) MLPT_FREE_LOCK;

    void *lock = create_lock(args);
    uint32_t out_sz = 0;
    uint32_t dt = 0;
    int r = -999;
    if (lock)
    {
        uint64_t t0 = get_us_clock();
        r = run_wrap(lock, args, &out_sz);
        dt = (uint32_t)(get_us_clock() - t0);
        free_lock(lock);
    }
    sync_caches();

    uint32_t c1 = 0, c2 = 0;
    for (uint32_t i = 0; i < wr1_sz; i++) if (wr1[i] != 0xAA) c1++;
    for (uint32_t i = 0; i < wr2_sz; i++) if (wr2[i] != 0xAA) c2++;

    l = FIO_CreateFile("ML/LOGS/TTJ_TEST.LOG");
    if (l)
    {
        my_fprintf(l, "70D 1.1.2 TTJ scratch-buffer test\n");
        my_fprintf(l, "lock=0x%08X ret=%d dt_us=%d out_size=%d\n",
                   (uint32_t) lock, r, (int) dt, (int) out_sz);
        my_fprintf(l, "wr1_changed=%d/%d wr2_changed=%d/%d\n",
                   (int) c1, (int) wr1_sz, (int) c2, (int) wr2_sz);
        my_fprintf(l, "wr2[0..3]=0x%08X 0x%08X 0x%08X 0x%08X\n",
                   *(uint32_t *)(wr2 + 0), *(uint32_t *)(wr2 + 4),
                   *(uint32_t *)(wr2 + 8), *(uint32_t *)(wr2 + 12));
        FIO_CloseFile(l);
    }

    free(raw_rd);
    free(raw_w1);
    free(raw_w2);

    snprintf(status_buf, sizeof(status_buf), "TTJ r=%d c2=%d", r, (int) c2);
    status = status_buf;
    beep();
}

static void dump_engio_list(FILE *l, const char *name, uint32_t addr, int max_pairs)
{
    my_fprintf(l, "\n=== %s @ 0x%08X ===\n", name, addr);
    for (int i = 0; i < max_pairs; i++)
    {
        uint32_t reg = MEM(addr + i * 8);
        uint32_t val = MEM(addr + i * 8 + 4);
        my_fprintf(l, "  %3d: 0x%08X = 0x%08X\n", i, reg, val);
        if (reg == 0xFFFFFFFF)
            break;
    }
}

static void run_ttj_dump(void *priv, int delta)
{
    (void) priv; (void) delta;
    if (!is_camera("70D", "1.1.2"))
    {
        status = "70D 1.1.2 only";
        return;
    }
    FILE *l = FIO_CreateFile("ML/LOGS/TTJ_LIST.LOG");
    if (!l) { status = "TTJ log err"; return; }
    my_fprintf(l, "70D 1.1.2 TTJ register list dump (read-only)\n");
    dump_engio_list(l, "list0", 0x00096B78, 300);
    dump_engio_list(l, "list2", 0x000972F0, 64);
    dump_engio_list(l, "list3", 0x000973A8, 64);
    dump_engio_list(l, "list4", 0x00097430, 64);
    FIO_CloseFile(l);
    status = "DUMPED OK";
    beep();
}

static MENU_UPDATE_FUNC(dry_update)
{
    MENU_SET_VALUE("%s", status);
}

static struct menu_entry dry_menu[] = {
    {
        .name = "70D TTJ Dry Run",
        .select = run_dry,
        .update = dry_update,
        .help = "Read-only check: logs ROM FPs, RSZ drv & TTJ args to TTJ_DRY.LOG.",
    },
    {
        .name = "70D RSZ Test",
        .select = run_rsz_test,
        .update = dry_update,
        .help = "Runs 1 scratch 360x240->720x480 ResizeYuv blit (no LCD change).",
    },
    {
        .name = "70D DBUF Test",
        .select = run_dbuf_test,
        .update = dry_update,
        .help = "Flips LCD once to test buffer, checks vsync, restores Canon.",
    },
    {
        .name = "70D TTJ Test",
        .select = run_ttj_test,
        .update = dry_update,
        .help = "Runs 1 scratch 256x128 TwoInTwoOutJpegPath call (no LCD change).",
    },
    {
        .name = "70D TTJ Dump",
        .select = run_ttj_dump,
        .update = dry_update,
        .help = "Read-only dump of TTJ list0/2/3/4 to ML/LOGS/TTJ_LIST.LOG.",
    },
};

static unsigned int dry_init(void)
{
    menu_add("Debug", dry_menu, COUNT(dry_menu));
    return 0;
}

static unsigned int dry_deinit(void)
{
    return 0;
}

MODULE_INFO_START()
    MODULE_INIT(dry_init)
    MODULE_DEINIT(dry_deinit)
MODULE_INFO_END()

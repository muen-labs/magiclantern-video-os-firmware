# Canon EOS 70D 1.1.2 — Hardware Playback Notes (Static ROM1.BIN)

All addresses and fingerprints below were verified offline against `ROM1.BIN`
(`MAIN_FIRMWARE_ADDR = 0xFF0C0000`, base `0xFF000000`, 16 MB).

## 1. Status (Verified on Real 70D 1.1.2 Hardware)
- **18 / 18 ROM fingerprints:** `[OK]` (`TTJ_DRY.LOG`)
- **`ResizeYuv` (`mlp_resize.h`):** **proven working, bit-exact (`691,200 / 691,200` B), `3.09 ms`** (`RSZ_TEST.LOG`: `top=0xC040C040 mid=0x60C060C0 bot=0x60C060C0`)
- **`mlp_dbuf` (`mlp_dbuf.h`):** **proven working in real `mlv_play` playback** (CPU `mlp_render` → `mlpd_back()` → `sync_caches()` → `mlpd_flip()`, deployed `mlv_play.mo` `08618ab8...`, confirmed fine on camera)
- **`TwoInTwoOutJpegPath` (`mlp_ttj_70d.h`):** prototype compiled cleanly (`-Wall -Wextra -Werror`). On camera (`CRASH02.LOG`), `TTJ` passed `0xFF42CE00` → `0xFF42DBB8` → `0xFF42D518` (`TTJ_START`) and hit `ASSERT: IsSuiteSignature(hSuite)` at `PackMem.c:1115` via `0xFF42D894 -> 0xFF641C68 -> 0xBD8C`, proving `WR1` (`args+0x88`) expects a Canon `PackMem` Suite handle rather than a raw `fio_malloc` pointer. Next step: inspect `0xFF42D894` statically to disable `WR1` (YUV422-only on `WR2` / EDMAC `0x14`) or wrap a `PackMem` suite.

---

## 2. `mlp_dbuf.h` (70D 1.1.2)
- `disp_addr`: `0x7B3EC + 0xEC` (`YUV422_LV_BUFFER_DISPLAY_ADDR`)
- `SetImageVramParameter`: `0xFF13AF14` (`0xE92D4030`, FNV `0x5486EC60`)
- `PostEvent26`: `0xFF13AD74` (`0xE92D4FF8`, FNV `0x53AD93F6`)
- `Event26Handler`: `0xFF134504` (`0xE92D43F0`, FNV `0x92846095`)
- `AsyncEnableImagePhysicalScreenParameter`: `0xFF13B040` (`0xE92D40F8`, FNV `0x66DA18DF`)

## 3. `mlp_resize.h` (70D 1.1.2)
- `drv`: `0x0009C83C`
- `res_list`: `0xFFBE0B90`, `res_count = 25`, FNV `0x80D8DC4E`
- `ResizeYuv_sync`: `0xFF435428` (`0xE92D40F0`, FNV `0xD1A9FBBF` — matches EOS M & 700D)
- `SetParameterResizeYuv`: `0xFF434580` (`0xE92D40F8`, FNV `0x904DCCCF`)
- `RequestResizeYuv`: `0xFF434E5C` (`0xE92D40F8`, FNV `0x1DCC9BA8`)
- `ResizeYuv_finish`: `0xFF4351F0` (`0xE92D4038`, FNV `0x74ED0CF8`)
- `AsyncLock`: `0xFF2C0D38` (`0xE92D41FC`, FNV `0x562CB6BD`)
- `UnLockEngineResources`: `0xFF2C0B00` (`0xE92D47FC`, FNV `0x27548E69`)
- `CreateResLockEntry`: `0xFF2C049C` (`0xE92D47F0`, FNV `0xF65FD0B7`)

## 4. `TwoInTwoOutJpegPath` (`TTJ`) — Decoded from `SsDevelopState.c` / `lvcdevStartDev`
70D 1.1.2 has no `FourIn3OutDevelopPath`. It shares the same ISP register blocks
(`0xC0F08000`, `0xC0F0E000`, `0xC0F1A000`, `0xC0F20000`, `0xC0F21000`) and uses
`TwoInTwoOutJpegPath` (`TTJ`) for RAW→JPEG+YUV422:

### 4-Call Sequence
```c
/* 1. Pure struct fill from ROM (zero HW access) */
((void (*)(void *, uint32_t *, int)) 0xFF3729BC)(NULL, args, 0);
/* 2. Populate frame dimensions & buffer addresses in args (0xA8 bytes) */
/* 3. Lock -> Run -> Unlock */
void *lock = ((void *(*)(uint32_t *)) 0xFF42CE00)(args);
int r      = ((int (*)(void *, uint32_t *, uint32_t *)) 0xFF42DC04)(lock, args, &out_size);
((void (*)(void *)) 0xFF42CE30)(lock);
```
Inside `0xFF42DC04` (`TTJ_wrap1`):
- `0xFF42DBB8(lock)` — locks engine resources
- `0xFF42D518(args)` — configures ISP tables & EDMACs
- `0xFF42D240(args)` — waits for completion

### Direct Callers
- `0xFF25635C..0xFF256374` (`lvcdevStartDev`, writes `LV%06d.jpg` / `LV%06d.422`)
- `0xFF16AA94` (`SsDevelopState.c`, calls `0xFF3729BC` then `0xFF42CE00`)

### `args` Struct Layout (`0xA8` bytes = 42 words)
| Offset | Field | Default from `0xFF3729BC` |
|---|---|---|
| `+0x00` | `res_list` | RAM `0x00096A80` (`count = 62`) |
| `+0x04` | `res_count` | `0x3E` (62) |
| `+0x08` | `engio list0` | RAM `0x00096B78` |
| `+0x0C` | `engio list1` | `0` (NULL) |
| `+0x10` | `engio list2` | RAM `0x000972F0` |
| `+0x14` | `engio list3` | RAM `0x000973A8` (`+0xB8`), or `0x00097320` if `r2 == 1` |
| `+0x18` | `engio list4` | RAM `0x00097430` |
| `+0x1C..+0x34` | optional lists/tables | `0` |
| `+0x38` (u16) | `lucky_enable` | `0xFFFF` |
| `+0x3A` (u16) | width / param | caller-supplied |
| `+0x3C` (u16) | height / param | caller-supplied |
| `+0x40` | flag | `0` |
| `+0x44` (u8) | mode | `0` (`8` in `lvcdevStartDev`) |
| `+0x48..+0x5C` | **RD1** EDMAC (24 B) | ch `10` (`0x0A`), `2`, `0x60000000`, `0x34`, `0`, `0x000EE72A` |
| `+0x60..+0x74` | **RD2** EDMAC (24 B) | ch `26` (`0x1A`), `4`, `0`, `0x21`, `0`, `0` |
| `+0x78..+0x8C` | **WR1 (JPEG)** EDMAC (24 B) | ch `21` (`0x15`), `0`, `0`, `5`, `0`, `0` |
| `+0x90..+0xA4` | **WR2 (YUV422)** EDMAC (24 B) | ch `20` (`0x14`), `2`, `0`, `3`, `0`, `0x00002EE0` |

Note: `WR2 (YUV422)` uses EDMAC `0x14` (`20`), the same output channel as EOS M and 700D.

## 5. `TwoInOneOutDevelopPath` (`TOD`) Summary
- State pointer: `0x000A6C7C`
- PPR LUT base: `0xC0F08000` (`0xFF7A5A44`)
- Table bases: `0xC0F1A000`, `0xC0F20000` (`0x1000` B), `0xC0F21000` (`0x7E0` B), `0xC0F0E000` (`0x188` B)
- Entry points: `TOD_START = 0xFF7A5790`, `TOD_STOP = 0xFF7A55B4`, `TOD_LOCK = 0xFF7A5B08`, `TOD_WR1_DONE = 0xFF7A5748`, `TOD_RD1_DONE = 0xFF7A56D8`, `TOD_RD2_DONE = 0xFF7A5710`

## 6. Probe Lesson Learned
- Do **not** hook `ENGIO_WRITE` (`0xFF2BC6C4`) on 70D 1.1.2 — it freezes the camera.
- `0xFF134D78` (captured once before freezing) is the LCD display state machine, not RAW develop.
- `mlp_probe_70d/` is kept in the worktree only for reference and is **not** deployed on the card.

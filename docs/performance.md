# CPU performance (PSP)

## CPU clock

The firmware starts homebrew at 222 MHz CPU / 111 MHz bus. At start-up (`plat::init`, before the audio
thread starts) the EBOOT reads the clock and raises it to **333 / 333 / 166 MHz** (PLL / CPU / bus, the
PSP's maximum) only if it is lower. A clock that ARK or a plugin already set higher is never lowered.

`env.txt` next to the EBOOT (the same KEY=VALUE file the test hooks use) can override it:

| Line | Effect |
|---|---|
| (none) | raise to 333 / 166 if lower |
| `clock=keep` | leave the clock as the firmware / CFW set it |
| `clock=222`, `266`, `300` or `333` | set exactly that CPU clock, bus = CPU / 2 (may lower it) |

Anything else is logged and ignored (default applies). `log.txt` gets one line with the clock before and
after, e.g. `clock: before cpu 222 / bus 111 MHz, set 333/333/166, after cpu 333 / bus 166 MHz`. On real
hardware that line shows whether ARK's own CPU-speed setting overrides ours.

**Battery:** 333 MHz draws more power than 222 MHz, so a charge lasts less; how much was not measured here
(depends on model, battery age, screen brightness and Wi-Fi). Players who prefer battery life put
`clock=222` (or `clock=keep`) in `env.txt`. UNTESTED on hardware (2026-12-13).

**ARK overrides it (PSP-E1000, ARK, 2026-12-13):** with ARK's in-game CPU clock set to 333, the log reads
`clock: before cpu 333 / bus 166 MHz, set 222/222/111, after cpu 333 / bus 166 MHz`: the call reports no error
but the clock stays where ARK put it, so `clock=222|266|300` only works when ARK's own in-game clock
setting is left at its default. The default (raise if lower) never conflicts with ARK.

## FPU traps

The Allegrex FPU can trap on divide-by-zero / invalid operations; on the PSP a trap kills the game with no
log. Desktop builds enable the same traps (`feenableexcept`, `FTLPSP_FPE=0` turns them off) so such bugs
show up under ASan.

PSP builds: CMake option `FTLPSP_FPU_TRAPS`. Default ON (traps kept) for Debug / RelWithDebInfo (the local
default), OFF for Release / MinSizeRel (CI release EBOOTs). OFF calls `pspSdkDisableFPUExceptions()` on
every thread we create (main, exit callback, audio, loader / worker threads via `plat::threadStart`): the
FPU control register is per thread. A bad division then gives inf / NaN instead of a crash. The log says
`fpu traps on|off`. The option is cached: after switching `CMAKE_BUILD_TYPE` in an existing build dir,
pass `-DFTLPSP_FPU_TRAPS=ON|OFF` explicitly. UNTESTED on hardware (PPSSPP does not emulate the traps).

## Measuring frame time

Every PSP build logs a line every 600 frames (~10 s):

```
frame: cpu avg 2.10 ms max 6.41, ge wait avg 0.02, cpu+ge max 6.43, over 16.7 ms 0/600
```

`cpu` = main-thread time from the last buffer swap to `endFrame` (input, sim, building the display list,
plus any time the higher-priority audio thread takes meanwhile); `ge wait` = waiting for the GE to finish
the frame; `over 16.7 ms` = frames that missed the next vblank. `audio: mix N% cpu` (every 10 s) is the
mixer's share of real time.

Busy-combat test (`env.txt`): `FTLPSP_SANDBOX=1`, `FTLPSP_AUTOPLAY=1`, `FTLPSP_ENEMY=BOSS_1` (the flagship),
`FTLPSP_SECTOR=8`, `FTLPSP_FIRE=1:3`, `FTLPSP_BOARD=2:2`, `FTLPSP_GODMODE=1`, plus `clock=222` or
`clock=333`. The fight lasts ~25 s (our crew dies to fire and boarders); the windows at 10-30 s are the
fight, the first one includes loading.

### Results (2026-12-13, PPSSPPHeadless, Release EBOOT)

| | 222 MHz | 333 MHz |
|---|---|---|
| frame cpu avg (fight windows) | 2.10 / 2.30 ms | 1.37 / 1.49 ms |
| frame cpu max | 6.41 ms | 4.84 ms |
| after the fight (idle combat screen) | 2.00 ms | 1.31 ms |
| mixer, 8 voices + music | 12.0% | 8.0% |
| mixer, 1 voice + music | 6.0% | 4.0% |

PPSSPP counts roughly one cycle per instruction and does not model cache misses or the slower bus, so the
ratio is exactly the clock ratio (1.5x) and absolute times are far below the real PSP's. These numbers
only show that the clock change takes effect; **real hardware numbers are still needed** (same `env.txt`,
read `log.txt`).

### Real hardware (2026-12-13, PSP-E1000, ARK clock 333 MHz, Release EBOOT)

Both runs ran at 333 / 166 MHz (ARK kept its clock over `clock=222`, see above), so there is no 222 MHz
baseline yet.

| window | frame cpu avg | cpu max | GE wait avg | missed vblanks | mixer |
|---|---|---|---|---|---|
| boot + loading | 9.2-9.6 ms | 0.9-1.2 s (loading) | 0.8 ms | 15/600 | 5.1% (2 voices) |
| fight | 4.7 ms | 26-28 ms | 0.6 ms | 2-3/600 | 8.8% (8 voices) |
| fight | 5.0 ms | 25-27 ms | 0.3 ms | 3/600 | 6.2% (4 voices) |
| after the fight | 4.5 ms | 25 ms | 0.8 ms | 2/600 | 4.5% (1 voice) |

The real PSP is ~3.5x slower than PPSSPP's cycle count suggests, but an average frame still uses under a
third of the 16.7 ms budget; the misses are single ~25 ms spikes (2-3 per 10 s), worth chasing next.

## Music decoding (sceAtrac idea)

Music is IMA ADPCM decoded in software in the mixer, both layers (explore / battle) always, so the
crossfade stays in sync. In the emulator the mixer with one sound effect playing takes ~6% of real time at
222 MHz, so music decoding plus output is at most that; each extra voice adds ~1%. On hardware at 333 MHz
the mixer takes 4.5% (1 voice) to 8.8% (8 voices): music is at most ~4% of the CPU, so sceAtrac is not
worth its risk now. A cheaper first step would be skipping the
decode of a layer at zero gain (IMA blocks decode independently, so it can resume at any block).

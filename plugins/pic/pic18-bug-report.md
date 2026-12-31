# PIC18F4520 work — bugs found, fixed, and observed

Date: 2026-12-31
Scope: bugs discovered while implementing PIC18F4520 support in
`plugins/pic` (commits `2254128a`, `290488c9`, `5f340e63`).
Host (`src/`) was **not** modified. Severity is judged for the PIC
plugin as a whole, not only PIC18.

---

## Fixed

### BUG-2 — Compare/PWM first match not scheduled on enable
- **Severity:** Medium (all PIC cores, not just PIC18)
- **Location:** `plugins/pic/src/picocunit.cpp`,
  `PicOcUnit::configure`, `PicPwmUnit::configure`
- **Found by:** `18F4520_test5` (capture) and `18F4520_test6`
  (compare-set) — pin never changed at the programmed match value.
- **Symptom:** If firmware writes `CCPRx` **before** `CCPxCON`
  (the usual init order), the first compare/PWM match only happened
  after the **next full timer overflow** instead of at `CCPRx`.
- **Root cause:** `ocrWriteL/H` only schedule a match event when the
  unit is already enabled; `configure()` enabled the unit but never
  scheduled an event. The first event then came from the timer's
  overflow handler re-scheduling its OC units.
- **Fix:** At the end of both `configure()` methods, if enabled and the
  timer is running, call `sheduleEvents(m_timer->ovfMatch(),
  m_timer->getCount())`.
- **Fixed in:** `290488c9`

### BUG-3 — CCP sub-units' `setup()` never called (uninitialised reg bits)
- **Severity:** Medium (latent, all PIC cores)
- **Location:** `plugins/pic/src/picccpunit.cpp`, `PicCcpUnit::setup`
- **Found by:** code inspection while adding PIC18 CCP support.
- **Symptom:** `PicPwmUnit00::setup()` (captures `DCxB0/DCxB1` duty
  low bits) and `PicOcUnit::setup()` (captures `GO/DONE` for compare
  special-event) were never invoked — the sub-units are not in the
  MCU module list, so `eMcu::setup()` never reaches them. Their
  `regBits_t` members stayed uninitialised, so PWM duty bits [1:0]
  effectively read as garbage/zero and special-event mode could not
  set GO correctly.
- **Fix:** `PicCcpUnit::setup()` now calls `setup()` on the capture,
  compare and PWM sub-units (all are no-ops or pure reg-bit captures,
  safe for every core).
- **Fixed in:** `290488c9`

---

## Observed, not fixed (plugin)

### OBS-1 — `PicCcpUnit` destructor leaks compare/PWM sub-units
- **Severity:** Low (leak at circuit teardown only)
- **Location:** `plugins/pic/src/picccpunit.cpp`, `~PicCcpUnit`
- **Detail:** Deletes only `m_capUnit`; `m_comUnit` and `m_pwmUnit`
  are leaked. Pre-existing; harmless for process-lifetime objects,
  visible in valgrind/leak reports when circuits are recreated.

### OBS-2 — OC units schedule events while disabled
- **Severity:** Low (wasted events only)
- **Location:** `src/microsim/mcuocunit.cpp` (`McuOcUnit::sheduleEvents`),
  `plugins/pic/src/picocunit.cpp` (`PicPwmUnit::ocrWriteL`)
- **Detail:** Events are scheduled/inserted even when the unit is not
  enabled; `runEvent()` then returns immediately. Correctness is kept
  by the guard in `runEvent()`. Noted because it interacts with BUG-2's
  fix (scheduling is now done from more places).

### OBS-3 — `Interrupt::enableFlag` is non-virtual
- **Severity:** Low (design limitation)
- **Location:** `src/microsim/mcuinterrupts.h` (host, not modified),
  `src/microsim/mcucreator.cpp` (`createInterrupt` watches
  `&Interrupt::enableFlag` directly)
- **Detail:** Per-interrupt subclasses cannot intercept enable changes.
  For PIC18 dual-global gating (`GIEH`/`GIEL`/`IPEN`) the workaround
  lives in `Pic18Core::updateGlobals()` (re-pend/remove from the
  interrupt pending list on INTCON/RCON/PIE writes, plus gating in
  `Pic18Interrupt::raise`). Works, but a virtual `enableFlag` (or a
  hook) would be cleaner host-side.

---

## Host behaviour gotcha (worked around in plugin, not changed)

### GOTCHA-1 — `writeReg` emits watchers before storing the new value
- **Location:** `src/microsim/mcudataspace.cpp`, `DataSpace::writeReg`
- **Detail:** `regSignal->emitValue(v)` runs **before**
  `m_dataMem[addr] = v`. Watchers that use their `val` argument are
  fine; watchers that re-read RAM (e.g. `getRegBitsBool(bits)` on the
  register pointer) see the **old** value — one write behind.
- **Impact/workaround:** `Pic18Core::updateGlobals()` /
  `updatePriorities()` initially kept host interrupts permanently
  disabled for this reason (found via `18F4520_test2`). Fixed locally
  by re-evaluating globals/priorities in `Pic18Core::rawWrite()`
  *after* `Mcu8bits::SET_RAM` stores the byte.
- **Recommendation (host, optional):** documenting the ordering is
  enough; changing store/emit order is risky because the
  `m_regOverride` mechanism in `writeReg` depends on callbacks
  running before the store. No host change made.

---

## Test-harness issues found (not product bugs)

Recorded to save future debugging time; all were in the hand-written
test firmware/model, not in the plugin:

1. `MOVF f,d,a` argument order in the test assembler — `MOVF(0x30,1,0)`
   meant d=1,a=0 (write-back), not banked read. Caused a phantom
   core "banking" failure.
2. Capturing STATUS with `MOVF STATUS,W` clobbers Z/N before the
   flags can be folded into a checksum — must use `MOVFF STATUS,...`.
3. Equality-based caps (`if CNT==40`) don't cap after overshoot;
   use `CPFSGT` for saturating counters.
4. A stale `~/.local/share/simulide/backup.sim2` makes headless
   BatchTest runs hang on a recovery dialog — delete it before
   batch runs (`rm -f ~/.local/share/simulide/backup.sim2`).

---

## Verification summary for the fixes above

- `18F4520_test1..9` (repo `resources/PIC/examples/18F4520/`) — all pass.
- PIC14 smoke: `16F1826_T0` example (modified `PicTimer0`) still loads
  and runs.
- No files under `src/` were modified (`git diff -- src/` empty at
  every step).

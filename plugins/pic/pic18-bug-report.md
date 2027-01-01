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

### BUG-4 — PIC18 ADC never started: GO/DONE bit alias missing
- **Severity:** High for PIC18 ADC (conversions silently never start)
- **Location:** `plugins/pic/resources/PIC/p18F45x0/p18F4520_regs.xml`
  (ADCON0 `bits=`)
- **Found by:** `18F4520_test10` — firmware polled GO/DONE forever.
- **Root cause:** `PicAdc::setup()` looks up the bit name `GO/DONE`.
  The XML declared the bit as `GO|NOT_DONE`, which only creates the
  aliases `GO` and `NOT_DONE`. `getRegBits("GO/DONE")` therefore returned
  mask 0, so `getRegBitsBool` was always false and `startConversion()`
  was never reached.
- **Fix:** bits attribute changed to `GO|GO/DONE|NOT_DONE`.
- **Fixed in:** ADC commit (see git log)

### BUG-5 — PIC18 ADC clock prescaler table in PIC14 order
- **Severity:** Medium (wrong conversion time, and FRC not recognised)
- **Location:** `plugins/pic/resources/PIC/p18F45x0/p18F4520_perif.xml`
  (`<adc ... prescalers=>`), `plugins/pic/src/picadc.cpp`
  (`PicAdc18::configureC`)
- **Found by:** code review while debugging BUG-4.
- **Root cause:** the list was copied from the PIC14 ADC order
  (`2,4,8,0,32,64,128,0`). PIC18 ADCS2:0 is FOSC/2, FOSC/8, FOSC/32,
  FRC, FOSC/4, FOSC/16, FOSC/64, FRC. The base `PicAdc::setAdcClock`
  also treats only index 3 as FRC, so index 7 would have been treated as
  a divider of 0.
- **Fix:** prescalers `2,8,32,0,4,16,64,0`; `PicAdc18::configureC`
  computes the clock itself, treating 3 and 7 as FRC.
- **Fixed in:** ADC commit (see git log)

### BUG-7 — EECON1 bit positions wrong (RD/WR/WREN)
- **Severity:** High for EEPROM (writes/reads hit the wrong bits)
- **Location:** `plugins/pic/resources/PIC/p18F45x0/p18F4520_regs.xml`
- **Found by:** comparing the register XML with the 18F4620/18F4520 bit map
  while adding the 4620. `18F4520_test9` did not catch it: the test firmware
  used the same wrong bit numbers as the XML.
- **Root cause:** EECON1 was declared `0,RD,WR,WREN,...` (RD at bit 1).
  Datasheet: `RD` bit 0, `WR` bit 1, `WREN` bit 2, `WRERR` bit 3,
  `FREE` bit 4, `CFGS` bit 6, `EEPGD` bit 7.
- **Fix:** bit list corrected. `make_mssp_tests.py` test9 regenerated to
  set WREN/WR/RD at the datasheet positions. Test9 still passes.
- **Fixed in:** sibling-device commit (see git log)

Same review also corrected T3CON (`T3CCP1` bit 3, `T3CCP2` bit 6),
OSCCON (`IOFS` bit 2, `OSTS` bit 3) and ADCON2 (bit 6 unimplemented,
`ADFM` bit 7). Those bits were unused by the bound modules.

### BUG-6 — CMCON and CVRCON bit positions wrong in the 4520 register XML
- **Severity:** Medium (comparator/CVREF would read and write the wrong bits)
- **Location:** `plugins/pic/resources/PIC/p18F45x0/p18F4520_regs.xml`
- **Found by:** datasheet check while implementing the comparators
  (`18F4520_test11`, `18F4520_test12` design).
- **Root cause:** written from memory. CMCON had `C1OUT,C2OUT` at bits 3-4
  and `CIS` at bit 5; the datasheet has `C2OUT` bit 7, `C1OUT` bit 6,
  `C2INV` bit 5, `C1INV` bit 4, `CIS` bit 3, `CM2:0` bits 2-0. CVRCON had
  `VREF` and `CVREN`/`CVROE` in the wrong places; the datasheet has
  `CVREN` bit 7, `CVROE` 6, `CVRR` 5, `CVRSS` 4, `CVR3:0` 3-0.
- **Fix:** bit lists corrected to the datasheet layout. CMCON also gets
  `reset="00000111"` and `mask="00111111"` so the read-only C1OUT/C2OUT
  bits are not writable by firmware.
- **Fixed in:** comparator commit (see git log)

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

- `18F4520_test1..9` (test circuits, kept in the workspace of MCU_expert) — all pass.
- PIC14 smoke: `16F1826_T0` example (modified `PicTimer0`) still loads
  and runs.
- No files under `src/` were modified (`git diff -- src/` empty at
  every step).

---

## Corrections of 2027-01-01 (checked against DS39631E)

Every instruction was compared with a model of the datasheet, 63 small programs check the peripherals, and reset values,
masks and bit names were compared with Microchip's description of the chip. Where this section and the text above differ
(OBS-3, GOTCHA-1), this one is right.

Core (`pic18core`):
- PCLATH/PCLATU are only loaded when PCL is read; writing PCL jumps.
- PREINC increments before the access; PLUSW, INDF of INDF and addresses without memory as in the chip.
- RLNCF/RRNCF rotate, DAW, BRA takes 2 cycles, flags when STATUS is the destination, TBLRD past the end of the flash.
- Stack: 31 levels, TOS and STKPTR can be written, STKFUL/STKUNF, reset when STVREN = 1.
- RESET, watchdog and stack resets also reset the peripherals and keep the RAM; RCON tells the cause.

Interrupts: the core looks at the flags, the enable bits, GIEH/GIEL/IPEN and the priority after each instruction. No
interrupt is lost, a high one can interrupt a low one, RETFIE sets the right enable bit, INT0 is always high.

Clock and watchdog: OSCCON and OSCTUNE (`PicIntOsc18`), HSPLL x4 / no PLL, watchdog of 4 ms with WDTPS and SWDTEN (`PicWdt18`).

Data files: reset values (IPR1, IPR2, RCON, TRISE, TXSTA, BAUDCON, ADCON1, T0CON...), masks and names; pull-ups with RBPU; change
interrupt only in RB4-RB7.

Shared modules (they change other PICs too):
- Flags: clearing one keeps the others pending. PEIE is used in PIC14 and PIC14e.
- SPI: polarity of CKE, speed, TMR2/2, BF. SPI no longer touches SSPBUF writes of I2C: the I2C master sends data again.
- Timer0 T0SE, Timer2 postscaler only for the interrupt, USART BRG16, ADC conversion time, watchdog reset.
- PORTB in bank 2 (16F87x, 16F88x, 16F72), INTCON in banks 2 and 3 (16F88), BAUDCTL of 16F88x.

Firmware of tests 1, 3, 4 and 5 had to be corrected, it relied on these faults: PREINC that decremented, TMR2IP = 0 after
reset, and PEIE = 0 with a peripheral interrupt.

## Models and gaps added on 2027-01-01

New models: 18F2420, 2520, 2525, 2620, 4420, 4525. Registers, masks, reset values, RAM, program memory and EEPROM of the 8 chips were compared with Microchip's device files. Common data is in `PIC/p18F45x0`: `pins28_*` and `pins40_*` hold what depends on the package.

Added, from DS39631E:

- CCP (`pic18ccp.cpp`): CCP2MX, Timer1 or Timer3 for capture and compare, duty cycle latched at each period, only CCP2 starts the ADC, no CCPxIF in PWM mode.
- ECCP1: half-bridge with dead band, full-bridge forward and reverse, polarity, direction change, auto-shutdown (FLT0, comparators, program) and restart. 28 pin chips: auto-shutdown of CCP1.
- Timers: buffer of TMR0H and RD16, 32.768 kHz oscillator of Timer1 used by Timer1 and Timer3, synchronized external clock stops in Sleep.
- IDLEN, clock changed while timers, EUSART or I2C are running.
- Program memory: holding registers, erase of 64 bytes, block write (32 or 64 bytes), CPU stopped 2 ms, configuration words read by TBLRD.
- EUSART overrun (OERR), interrupt flags set by software, ADC acquisition time, conversion aborted with GO = 0, channels of 28 pin chips.
- RE0-RE2 can be outputs: `inpmask` of PORTE was wrong.

Changes in modules shared with other PICs:

- Compare modes 8 and 9 don't change the pin at Timer overflow, and the match value is loaded when the mode is set.
- CCPxIF is not raised in PWM mode.
- Timers and EUSART follow a clock change done by the program.
- EUSART overrun keeps the two bytes received before.
- Timer1 oscillator uses the prescaler and the counter can be read.
- A special event only starts the ADC if ADON = 1.

Only in PIC18 by now: an analog pin reads 0. Other PICs do the same (ANSEL), but 3 examples of 12F675 don't clear ANSEL and would stop.

Left out: PSP, HLVD, extended instruction set (XINST), auto-baud and wake-up of the EUSART, synchronous EUSART, two-speed start-up, fail-safe clock monitor, user IDs, device ID, writes to configuration words.

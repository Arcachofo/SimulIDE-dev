# Plan: Add PIC18F4520 (PIC18, 16-bit instruction word) to SimulIDE PIC plugin

Status: **decided / ready to implement**
Date: 2026-12-31
Plugin: `plugins/pic/` in `/media/user/soft/simulide/simulide_lauchpad/2.0.0`

## Decisions recorded

1. **First target device: PIC18F4520** (40-pin DIP, 32 Kbyte flash, no USB,
   classic peripherals, abundant MPLAB XC8 examples).
2. **v1 peripheral scope: ports + timers + interrupts only.**
   CCP, MSSP (SPI/I2C), USART, ADC, comparator, VREF, EEPROM-flash access are
   post-v1 (Phase 6), even where the existing modules look reusable.
3. **Dual-priority interrupts: yes, in v1 — staged.**
   Milestone 3a lands single-vector compatibility mode (`IPEN=0`, everything
   vectors to byte `0x0008`) to prove the timer-interrupt path end-to-end;
   milestone 3b (still v1 exit criteria) adds priority mode (`IPEN=1`,
   `GIEH/GIEL`, high `0x0008` / low `0x0018`, `RETFIE FAST` shadow restore).
   Rationale: the host `Interrupts` class already supports per-interrupt
   priority, and much XC8/sample code enables priorities; retrofitting later
   would touch the interrupt core, the XML vectors, and timer tests.

Out of scope: dsPIC30/33 (different 16-bit family), USB on PIC18F4550,
XINST extended instruction set, EEPROM writes via flash (EEPGD=1).

## 1. Current state (verified in tree)

- Core dispatch: `plugins/pic/src/piccreator.cpp:47-53` selects `Pic12` /
  `Pic14` / `Pic14e` from `core="Pic…"` in the device `.mcu` XML.
  `McuCreator::findMcuCreator` matches by prefix and the plugin registers
  prefix `"Pic"` (`src/picplugin.cpp`), so `core="Pic18"` routes to
  `PicCreator` with **no registration change**.
- Hierarchy: `Pic12Core/Pic14Core/Pic14eCore -> PicMrCore -> Mcu8bits ->
  Cpu8bits` (`src/microsim/cores/cpu8bits.h`, `mcu8bits.h`).
- `PicMrCore` is hard-wired to 12/14-bit ISA:
  - `runStep()` masks fetch `& 0x3FFF`, assumes 1-word instructions
    (`picmrcore.cpp:272-281,283-371`);
  - `setPC()` masks to 13 bits, syncs only `PCL` (`picmrcore.h:64-68`);
  - stack is a 2/8/16-entry circular array (`picmrcore.h:39-62`);
  - banking is `<<7` (RP0/RP1 or 5-bit BSR);
  - STATUS bits `C=0,DC=1,Z=2,PD=3,TO=4,RP0=5,RP1=6,IRP=7`
    (`picmrcore.h:10-12`).
- Host side already fits PIC18:
  - `m_progMem` is `uint16_t[]`; hex loading
    (`src/gui/memory/memdata.cpp:177,197-199`) divides byte addresses by
    `WordSize` and assembles little-endian words — correct for PIC18 with
    `progword="2"`. Config records above 64 Kbyte arrive via extended-linear
    (type 4) records — must be verified with a real XC8 hex (Phase 0).
  - `Mcu8bits::GET_RAM/SET_RAM` take `uint16_t` addresses and route through
    `getMapperAddr()` — a flat 4096-byte data space works.
  - `Cpu8bits` virtuals (`runStep`, `CALL_ADDR`, `RET_ADDR`, `getPC`,
    `exitSleep`) are everything a new core must provide.
- Build: `plugins/pic/build.sh` -> `../build_plugin.sh pic linux`.
  `pic.pro` globs `src/*.cpp`, so **no `.pro` change** for new sources.
  Resources are manual: every new file goes into `resources/pic.qrc` and
  devices into `resources/pics.xml`.

## 2. Key architectural decision: new core, not a `PicMrCore` subclass

| Aspect | PIC14 (`PicMrCore`) | PIC18F4520 |
|---|---|---|
| Instruction | 12/14-bit, 1 word | 16-bit; `CALL/GOTO/MOVFF/LFSR` are **2 words** |
| PC | word index, +1 | **byte address**, +2/step; `PCL/PCLATH/PCLATU`; `TBLPTR/TABLAT` |
| STATUS | `C,DC,Z,PD,TO,RP0,RP1,IRP` | `C,TO,PD,DC,Z,-,OV,N` (new `OV`,`N`; different positions) |
| Banking | `<<7` | `BSR<<8` (16 banks x 256 B); Access Bank `a=0`: `0x00-0x5F` RAM, `0x60-0xFF` -> SFR `0xF60-0xFFF`; `a=1`: `BSR:f` |
| Indirect | `INDF0/1` via `FSR0/1` | `FSR0/1/2` with `INDFn, PLUSWn, PREINCn, POSTINCn` |
| Stack | circular SW, 2/8/16 deep | 31-level HW stack, `STKPTR` (`SP[4:0],STKFUL,STKUNF`) + `TOSL/H/U` |
| Interrupts | single vector word `0x0004` | high byte `0x0008`, low byte `0x0018`; `IPEN`, `GIEH/GIEL`; shadow regs on high-prio `FAST` |
| Config | 1-2 words @ `0x2007`/`0x8007` | `CONFIG1L..7H` @ byte `0x300000-0x30000A` |

**Plan:** `Pic18Core : public Mcu8bits` (parallel to `PicMrCore`), reusing its
*patterns* (`setValue/setValueZ`, `add/sub`, `watchBitNames`) but with its own
STATUS enum, address resolver, stack, and decode.

Internal `m_PC` stays a **word index** `m_progMem[m_PC]`, consistent with the
debugger/monitor and with the existing XML `vector=` convention. Conversions
to byte address happen only at `PCL/PCLATH/PCLATU`, `CALL/GOTO/MOVFF/LFSR`
targets, `TBLPTR`, and interrupt vectors (XML vectors are written as word
addresses: reset `0x0000`, high `0x0004`, low `0x000C`).

Canonical SFR storage: `0xF60-0xFFF` in the flat 4096-byte data space.
Access-Bank translation is done in the core resolver; `<mapped>` aliases in
XML only where a peripheral register truly mirrors. Never duplicate a
`<register>` definition — duplicates get separate storage and watchers.

## 3. Phases

### Phase 0 — Reference material & encoding checklist (no code)
- Datasheets: PIC18F4520 family data sheet (register map, SFR addresses,
  config bits) + PIC18 instruction set summary (opcode map, cycle counts,
  2-word instructions, skip-over-2-word rule).
- Cross-check `T0CON/T1CON/T2CON/T3CON` bit names against what
  `PicTimer`/`PicTimer0/2/16bit` (`src/pictimer.h`) expect via `watchBitNames`
  (watchers match by bit **name string** in XML `bits="…"`).
- Verify with one real XC8-produced `.hex` for 18F4520 that
  `MemData::loadHex` correctly loads code + config at `0x300000`
  (type-4 extended-linear records, `addr /= WordSize`).
  - If it fails: small host fix in `src/gui/memory/memdata.cpp` is the only
    expected change outside the plugin; note it as a separate commit.

Exit: opcode table copied into `pic18core.cpp` comments; hex-load verified.

### Phase 1 — `Pic18Core` skeleton + memory model
New files: `src/pic18core.h`, `src/pic18core.cpp`.

- Ctor binds SFRs by name (`mcu->getReg(...)`): `WREG, STATUS, BSR,
  PCL, PCLATH, PCLATU, FSR0L/FSR0H, FSR1L/FSR1H, FSR2L/FSR2H,
  INDF0, INDF1, INDF2, PLUSW0..2, PREINC0..2, POSTINC0..2` (these last are
  *views*, handled in GET/SET_RAM, may not need storage),
  `STKPTR, TOSL, TOSH, TOSU, PRODL, PRODH, TABLAT, TBLPTRL, TBLPTRH, TBLPTRU`,
  shadow regs `WREG_SHAD, STATUS_SHAD, BSR_SHAD` (FAST high-prio return).
  Watch `BSR` writes (`watchBitNames("BSR0,BSR1,BSR2,BSR3", R_WRITE, …)`) to
  keep a cached `m_bsr`.
- STATUS enum for PIC18 (local to `pic18core.h`, do not touch the PIC14 one):
  `C=0, TO=1, PD=2, DC=3, Z=4, OV=6, N=7`.
- `setPC(uint32_t byteAddr)`: `m_PC = (byteAddr>>1) & 0xFFFFF`; write
  `PCL = byteAddr & 0xFF`, `PCLATH = (byteAddr>>8)&0xFF`,
  `PCLATU = (byteAddr>>16)&0xFF` into data memory. Writing `PCL` via
  `SET_RAM` reconstructs PC from `PCLATH:PCLATU:PCL` (LSB forced 0,
  per datasheet).
- `resolveAddr(uint16_t f, uint8_t a) -> uint16_t` (12-bit physical):
  `a==0 ? (f < 0x60 ? f : f | 0xF00) : ((m_bsr << 8) | f)`, then
  `m_mcu->getMapperAddr(...)`.
- `GET_RAM/SET_RAM(uint16_t addr)` overrides (signature from `Mcu8bits`):
  - Mapper first, then special-case physical SFR slots for `INDFn`
    (FSR value; PIC18 FSRs are 12-bit data addresses), `PLUSWn`
    (FSR + signed WREG), `PREINCn`/`POSTINCn` (FSR -/+1 around
    access), `PCL` write -> `setPC`, `TOSL/H/U` & `STKPTR` writes -> sync
    internal stack pointer/depth.
  - All other accesses delegate to `Mcu8bits::GET_RAM/SET_RAM` so register
    watchers (ports, timers) fire.
- Hardware stack: `uint32_t m_stack[31]` (byte addresses), `m_stkPtr`
  (0..31). Override `PUSH_STACK/POP_STACK/RET_ADDR`:
  push: if full set `STKFUL` per datasheet; pop: if empty set
  `STKUNF`, return `TOS`. After every push/pop sync `STKPTR` bits
  (`SP=m_stkPtr`, `STKFUL`, `STKUNF`) and `TOSL/H/U`.
  `PUSH/POP` instructions expose the same stack.
- `runStep()`: `instr = m_progMem[m_PC] & 0xFFFF`; `cyclesDone = 0`;
  `incDefault()` (+1 word, `cyclesDone=1`); `m_RET_ADDR = m_PC`;
  `decode(instr)`. Blank flash `0xFFFF` decodes as `NOP`.
- `reset()`: `Cpu8bits::reset()`; clear `WREG, BSR, STKPTR`, STATUS
  flags per reset table (use XML `reset=` masks where present),
  `m_stkPtr=0`.

Exit: core constructs against a stub `.mcu` XML (Phase 4 minimal version),
`NOP`/`MOVLW`/`MOVWF` already execution-correct.

### Phase 2 — Full base ISA decode (75 instructions)
Order in `decode()`: 2-word prefixes first, then control, bit, byte-oriented,
literal, misc — per datasheet opcode map. All masks on the 16-bit first word.

1. **2-word** (fetch second word `w2 = m_progMem[m_PC]`, advance PC again,
   `cyclesDone=2`; `w2` must match `1111…` else treat as NOP-padding):
   - `CALL s,k` `1110 110s kkkk kkkk` + `1111 kkkk kkkk kkkk`:
     target = `{w2[11:0], w1[7:0], 0}` byte address;
     `PUSH_STACK(ret)`; `s=1` also saves `WREG/STATUS/BSR` to shadow.
   - `GOTO k` `1110 1111 …` same target computation, `cyclesDone=2`.
   - `MOVFF fs,fd` `1100 ffff ffff ffff` + `1111 ffff ffff ffff`:
     12-bit flat addresses, direct `GET_RAM/SET_RAM` (no bank/access
     translation, but mapper + PCL/FSR specials apply).
   - `LFSR f,k` `1110 1110 00fn kkkk` + `1111 kkkk kkkk kkkk`: 12-bit literal
     into `FSR0/1/2`, `cyclesDone=2`.
2. **Branches:** `BRA`/`RCALL` (`1101 0nkk kkkk kkkk`, 11-bit signed word
   offset), `BC/BNC/BZ/BNZ/BO/BOV/BN/BNN` (`1101 0ccc nnnn nnnn`, 8-bit
   signed). Taken: PC += offset, `cyclesDone=2`; not taken: 1.
3. **Bit-oriented:** `BCF/BSF/BTFSC/BTFSS/BTG` — `10 0b bbb a ffff ffff`
   family. Skip instructions use `skipNext()` (below).
4. **Byte-oriented file** `op[15:10] d a f[7:0]`:
   `ADDWF, ADDWFC, ANDWF, CLRF, COMF, CPFSEQ, CPFSGT, CPFSLT, DECF, DECFSZ,
   DCFSNZ, INCF, INCFSZ, INFSNZ, IORWF, MOVF, MOVWF, MULWF, NEGF, RLCF,
   RLNCF, RRCF, RRNCF, SUBFB, SUBFWB, SUBWF, SWAPF, TSTFSZ, XORWF`.
   Helpers modelled on `PicMrCore::{add,sub,setValue,setValueZ}` but:
   - `add/sub/addwfc/subwfb`: also set `OV` (signed overflow) and `N`
     (bit7 of result); `DC` from low nibble as in `PicMrCore::add/sub`.
   - Signature `op(f, a, d)` resolving via `resolveAddr` then GET/SET_RAM;
     `CLRF` sets `Z`; `MOVWF` no flags; `MULWF` -> `PRODL/PRODH` unsigned
     8x8, no flags; `NEGF` = `0 - f`; compare-and-skip ops set no flags.
5. **Literal:** `ADDLW, SUBLW, SUBFWB` (with `C/DC/Z/OV/N` — `SUBLW`
   computes `k - W`), `ANDLW, IORLW, XORLW, MOVLW, MULLW, RETLW,
   MOVLB` (BSR = k&0x0F, refresh cache), `DAW` (decimal adjust on
   `WREG` using `C/DC`).
6. **Misc/control:** `NOP` (incl. unused `0x0000`-family -> NOP),
   `SLEEP` (clear `PD`, set `TO`, `m_mcu->sleep(true)` — pattern from
   `PicMrCore::SLEEP`), `CLRWDT` (set `PD/TO`, `m_mcu->wdr()`),
   `RESET` (`reset()` pattern as in 14e),
   `RETURN s` / `RETFIE s` (pop PC, `cyclesDone=2`; `s=1` restores shadow
   `WREG/STATUS/BSR`; `RETFIE` also `retI()` via `RETI()` helper),
   `PUSH`/`POP`.
7. **Table access (core-only):**
   `TBLRD*` / `TBLWT*` (`*, *+, +*, ++*`): `TABLAT` <=>
   `m_progMem[TBLPTR>>1]` low/high byte per `TBLPTR` bit0;
   post/pre-inc/dec of `TBLPTR` per variant. `TBLWT` writes land in
   `m_progMem` — no erase-cycle emulation in v1.
8. **`skipNext()` helper** for `DECFSZ, INCFSZ, DCFSNZ, INFSNZ, BTFSC,
   BTFSS, CPFSEQ, CPFSGT, CPFSLT, TSTFSZ`: when skip taken, peek next word;
   if it is a 2-word first word, advance PC by 2 (taken skip over 2-word
   instruction = 3 cycles total per datasheet).

XINST extended instructions: **not in v1** (config bit documented, decoded
as NOP with one `qDebug`). MOVFF/LFSR work regardless.

Exit: every base instruction covered; cycle counts per datasheet table.

### Phase 3 — Creator wiring, interrupts, config word

`src/piccreator.cpp/.h`:
- `createCore()`: add `if (m_core == "Pic18") return new Pic18Core(eMcu);`
- `progMemValue()`: add `Pic18 -> 0xFFFF`.
- `newInterrupt()`: add `Pic18 -> new Pic18Interrupt(...)`.
- `createCcpUnit()`: v1 — leave gated to Pic14/14e; add `Pic18` branch only
  in post-v1 Phase 6 (no CCP in v1 scope).

New `src/pic18interrupt.h/.cpp` (`Pic18Interrupt : PicInterrupt`):
- Ctor mirrors `PicInterrupt` (`m_autoClear=false`, `m_wakeup=0xFF`).
- Shadow context: on high-priority entry the core saves
  `WREG/STATUS/BSR` to shadow regs (same pattern as `Pic14eCore::
  saveContext/restoreContext`, but hardware-driven on PIC18); restore is
  done by `RETFIE FAST` in the core, `exitInt()` only does host
  global-enable restore. (On 4520 high-prio entry always shadows — there
  is no per-interrupt FAST select.)
- Priority/global enables: host `Interrupts` has a single `m_enabled`.
  Model PIC18 as: core watches `INTCON.GIEH`, `INTCON.GIEL`, `RCON.IPEN`
  writes and maps:
  - `IPEN=0` (3a): effective global = `GIEH` (a.k.a. GIE); all interrupts
    use high vector; priority bits ignored.
  - `IPEN=1` (3b): high-prio ints gated by `GIEH`, low-prio by `GIEL`,
    when both set high wins (host `priority` field, `setPriority(2/1)`).
  Verify against `McuCreator::createInterrupt`: per-interrupt
  `priority="1|2"` attribute already exists in XML. Timebox this part;
  if the host hook fights back, fall back to the `IPEN=0` model (3a) —
  but 3b is a v1 exit criterion.

Config word — new `PicConfigWord06` in `src/picconfigword.h/.cpp`,
type string `"06"` in `PicConfigWord::createCfgWord`:
- Addresses are **word** addresses in XML/`addCfgWord` (loader already
  divided by 2): `CONFIG1L=0x180000, CONFIG1H=0x180001, CONFIG2L=0x180002,
  CONFIG2H=0x180003, CONFIG3H=0x180005, CONFIG4L=0x180006, CONFIG4H=0x180007,
  CONFIG5L=0x180008, CONFIG5H=0x180009, CONFIG6L=0x18000A, CONFIG6H=0x18000B,
  CONFIG7L=0x18000C, CONFIG7H=0x18000D` (4520 subset; include only populated).
- Decode: `CONFIG1H` bits 3:0 `FOSC` -> PIC18 osc modes
  (HS/XT/LP/EC/ECIO/INTOSCIO/INTOSC/RC/RCIO via
  `intOsc()->configPins(ioI, ioO, clO)`); `CONFIG2H.WDTEN` ->
  `configWdt(bool)`; `CONFIG4L.MCLRE` -> `configRst(bool)`;
  `CONFIG4L.XINST` -> log only in v1; `LVP` ignored.
- `.mcu` XML: `<configwords name="CONFIG" type="06">` with `<word>` children
  mirroring `createCfgWord` in `piccreator.cpp:55-78`.

### Phase 4 — PIC18F4520 device definition (proof of life, ports only)
New resource files (plus `pic.qrc` + `pics.xml` entries):

- `resources/PIC/pic/pic18_regs.xml` — core SFR block `0xF60-0xFFF`:
  `INDF0..2, PLUSW0..2, PREINC0..2, POSTINC0..2` (dummy regs so names
  resolve — core intercepts access before storage), `FSR0L/H..FSR2L/H,
  WREG, STATUS` (with `bits="C,TO,PD,DC,Z,0,OV,N"`, `streg="STATUS"`),
  `BSR` (`bits="BSR0,BSR1,BSR2,BSR3,0,0,0,0"`),
  `PCL, PCLATH, PCLATU, STKPTR, TOSL, TOSH, TOSU, PRODL, PRODH, TABLAT,
  TBLPTRL/H/U`, shadow regs, `INTCON`
  (`bits="RBIF,INT0IF,TMR0IF,RBIE,INT0IE,TMR0IE,PEIE,GIEH"`),
  `RCON` (`bits="IPEN,0,0,0,0,NOT_RS,NOT_TO,NOT_PD"`).
  `<sleep name="SLEEP"/>` like `pic14_regs.xml`.
- `resources/PIC/p18F45x0/p18F4520_regs.xml` — device SFRs `0xF80-0xFFF`
  not in core block (`PORTA-E, TRISA-E, LATA-E, ADRESH/L, …` storage only —
  peripherals besides ports/timers declared so firmware accesses don't
  warn, but no modules bound except PORTA-E/TMR0-3 in Phase 5), GPR:
  Bank0 `0x000-0x05F` (Access, 96 B), Banks1-14 flat `datablock`s per
  datasheet RAM map (4520: 1536 B total; copy exact ranges — unimplemented
  ranges absent => reads 0, matching `Mcu8bits::GET_RAM`).
- `.../p18F4520_int.xml` — `<interrupts>` with every 4520 source:
  `priority` 2=high/1=low, `vector="0x0004"` (high, byte `0x0008`) /
  `0x000C` (low, byte `0x0018`), `enable=`/`flag=` bit names matching
  `INTCON/INTCON2/INTCON3/PIR1-3/PIE1-3` XML. RESET vector `0x0000`.
- `.../p18F4520_perif.xml` — ports + timers only (Phase 5);
  `<configwords type="06">`, `<intosc>`, `<wdt>` if generic creator paths
  are name-compatible (verify).
- `.../p18F4520.package` — 40-pin DIP; reuse
  `resources/PIC/packages/40pin.package` if pinout matches, else copy/adjust
  (check `p16F887.package` format).
- `resources/PIC/p18F4520.mcu`:
  `<mcu name="p18F4520" core="Pic18" data="4096" prog="16384" progword="2"
  eeprom="256" inst_cycle="4" freq="40000000">`
  + includes in same order as `p16F887.mcu` (`pic18_regs.xml`, device regs,
  int, perif), then `<port>` elements.
- `resources/pics.xml`: new `<itemset category="PIC/p18F" type="MCU">` with
  `p18F4520`. `resources/pic.qrc`: add every new file.

Exit: device appears in component list; loading an empty circuit and an
XC8 LED-blink hex runs; `RESET` vector lands at word 0.

### Phase 5 — Ports + timers (v1 peripherals)

Ports:
- Reuse `PicPort` (`src/picport.h`). 4520 differences:
  - `LATx` write / `PORTx` read: bind `<port outreg="LATA" inreg="PORTA"
    dirreg="!TRISA">` (verify attribute names in `p16F887.mcu:28`).
  - `TRISx` ordinary SFR access handled by GET/SET_RAM.
  - `ADCON1.PCFG` analog mux: v1 treats all pins digital, warns if PCFG
    != all-digital (no ADC in v1). `PicPort::configureA` may need no-op.
- Test: toggle all 5 ports, `PORT` read-back under external stimulus,
  direction changes.

Timers — audit each against `src/pictimer.{h,cpp}` factory
(types `800`=T0, `820`=T2, `160/161`=T1):
- **TMR0:** 4520 uses `T0CON` (`TMR0ON,T08BIT,T0CS,T0SE,PSA,T0PS2-0`), no
  `OPTION_REG`. `PicTimer0::configureA` reads `OPTION` bits by *name*
  (`m_T0CS,m_T0SE,m_PSA,m_PS`) — XML `T0CON` bit names must match exactly,
  `configregsA="T0CON"`. 16-bit mode (`T08BIT=0`, `TMR0L/H` pair):
  `PicTimer0` is 8-bit. v1: extend `PicTimer0` with 16-bit mode when
  `T08BIT=0` (guarded by bit presence) or new `PicTimer018` subclass —
  prefer extension. Prescalers list in XML must match `T0PS`.
- **TMR1:** `PicTimer160/161` reads `T1CON` by name
  (`TMR1ON,T1CKPS,T1OSCEN,T1SYNC,TMR1CS`) — names match 4520. Verify
  `configureClock()` subclass semantics vs 4520 `T1SYNC`; pick XML type
  `160` vs `161` accordingly, prefer XML fix over code fix.
- **TMR2:** `PicTimer2` reads `T2CON`/`PR2` by name — matches 4520. Reuse.
- **TMR3:** no existing type. v1: declare `TMR3L/H`+`T3CON` registers only,
  **or** clone 160 as type `162` if pure name-clone (timeboxed; otherwise
  defer to Phase 6).
- Timer interrupt sources wired in `p18F4520_int.xml`
  (`TMR0`: `INTCON.TMR0IE/IF`; `TMR1/TMR2`: `PIE1/PIR1` bits).

Exit: Timer0 toggles a pin at the right rate (8-bit; 16-bit if 5a lands);
TMR1/TMR2 overflow interrupts vector correctly in both IPEN modes.

### Phase 6 — Post-v1 (documented, not scheduled here)
- `Pic18` branch in `createCcpUnit`; `PicMssp/PicTwi/PicSpi`, `PicUsart`,
  `PicAdc` (new type for ADCON sample time), `PicComp`, `PicVref`,
  `PicEeprom` flash path, TMR3 type `162`.
- Sibling XMLs sharing `p18F45x0/` includes: `18F4620`, `18F45K20/18F25K22`
  (K-series config deltas), `18F2550/18F4550` (USB module absent).
- XINST decoding gated on `CONFIG4L.XINST`.

## 4. File inventory

New:
- `plugins/pic/src/pic18core.h` / `.cpp`
- `plugins/pic/src/pic18interrupt.h` / `.cpp`
- `plugins/pic/resources/PIC/pic/pic18_regs.xml`
- `plugins/pic/resources/PIC/p18F45x0/p18F4520_regs.xml`
- `plugins/pic/resources/PIC/p18F45x0/p18F4520_int.xml`
- `plugins/pic/resources/PIC/p18F45x0/p18F4520_perif.xml`
- `plugins/pic/resources/PIC/p18F45x0/p18F4520.package` (or reuse 40pin)
- `plugins/pic/resources/PIC/p18F4520.mcu`
- `plugins/pic/resources/PIC/examples/18F4520/...` test circuits + hex

Changed:
- `plugins/pic/src/piccreator.cpp/.h` — `createCore`, `progMemValue`,
  `newInterrupt` dispatch for `Pic18`
- `plugins/pic/src/picconfigword.cpp/.h` — `PicConfigWord06`, type `"06"`
- `plugins/pic/src/pictimer.cpp/.h` — TMR0 16-bit mode, maybe TMR3 `162`
- `plugins/pic/src/picport.cpp` — LATx binding / ADCON1 no-op if needed
- `plugins/pic/resources/pics.xml`, `plugins/pic/resources/pic.qrc`

Possibly (host, only if Phase 0 verification fails):
- `src/gui/memory/memdata.cpp` — type-4 record handling in `loadHex`

## 5. Test plan (no existing core unit-test harness; firmware-driven)

Build: `plugins/pic/build.sh` (and host build if memdata touched).

Hand-written/XC8 hex tests, results observable on PORT/LAT LEDs or the
MCU monitor memory view:

1. **Data movement/ALU:** `MOVLW/MOVWF/MOVF/ADDWF(+C)/SUBWF(-B)/ANDWF/
   IORWF/XORWF/COMF/INCF/DECF/NEGF/RLCF/RRCF/SWAPF/CLRF/MULWF/MULLW/DAW`
   — operands `0x00,0x01,0x7F,0x80,0xFF`, check `C/DC/Z/OV/N` via distinct
   LED patterns; verify `PRODL/H`.
2. **Literals/bit ops:** all literal ops; `BSF/BCF/BTG/BTFSC/BTFSS` on GPR
   and `PORTA`; `MOVLB` + banked access to bank 3; Access-Bank `f=0x80`
   hits SFR `0xF80`.
3. **Control:** `CALL/RETURN`, nested to depth 31, `GOTO` across 8K-word
   boundary, `BRA/RCALL` ±, all conditional branches, `DECFSZ` loop,
   skip over 2-word `GOTO` (cycle check via Timer1), `MOVFF`, `LFSR`,
   computed goto via `PCL` write.
4. **Indirect addressing:** `POSTINC0/PLUSW0/PREINC0/INDF0` (+FSR1/2) —
   fill table, checksum to a port; `PLUSW` negative offset.
5. **Stack/TOS:** `PUSH/POP`, read `TOSL/H` in subroutine, 32 nested calls
   -> `STKFUL` set per datasheet.
6. **Interrupts:** Timer0 blink at `IPEN=0` (vector `0x0004`); then
   `IPEN=1`: low-prio TMR1, high-prio TMR0 preempts, `RETFIE FAST`
   restores `WREG/STATUS/BSR`; interrupt during `SLEEP` wakes (INT0).
7. **Timers:** TMR0 prescaler ratios vs `T0PS`, TMR0 16-bit if implemented,
   TMR2 `PR2` match interrupt, TMR1 external clock on `RC0/T1OSO`.
8. **Regression:** existing PIC14/14e examples still load/run (dispatch +
   `progMemValue` are the risk surface); `picmrcore.*` untouched.

Cross-check encodings/cycles against datasheet opcode table and XC8 `.lst`.

## 6. Risks & mitigations

- **Hex config load >64K (type-4 records):** verify Phase 0 with a real XC8
  hex before writing config code; fix small/localised to `loadHex` if broken.
- **Dual-priority global-enable hook:** host `Interrupts` has one global
  flag. Mitigation: staged 3a/3b; 3b may need a core-side gate in
  `Pic18Interrupt::execute` rather than host changes — prefer host untouched.
- **Timer bit-name coupling:** timer classes watch hard-coded bit names;
  XML must reproduce them *exactly*. Mitigation: Phase 0 checklist; prefer
  XML fixes over code fixes.
- **PC-as-word-index vs debugger:** keeping word-index internally avoids
  host changes. `PCL` write edge cases (bit0) are the main trap — covered
  by tests 3/4.
- **4520 RAM map transcription errors:** copy ranges from datasheet memory
  map; a wrong `datablock` silently aliases RAM.

## 7. Order of work (implementation checklist)

1. Phase 0 verification (hex load; timer bit-name list).
2. `pic18core` skeleton + Phase 1 memory model + `NOP/MOVLW/MOVWF`.
3. Phase 2 decode groups (byte/literal -> bit -> misc -> 2-word ->
   branches -> table -> skip), testing per group (tests 1-5).
4. Phase 3a creator wiring + single-vector `Pic18Interrupt` + config06.
5. Phase 4 minimal `p18F4520` XML (ports/timers declared) -> LED blink runs.
6. Phase 5 port LAT binding + timers (TMR0 8-bit, TMR1, TMR2; TMR0 16-bit
   and TMR3 if timebox allows) with tests 6-7.
7. Phase 3b dual-priority interrupts; re-run tests 6-7 in both IPEN modes.
8. Regression pass (test 8), `pic.qrc`/`pics.xml` final check, example
   circuits under `resources/PIC/examples/18F4520/`.

## 8. Errata found during implementation (supersede sections above)

- **STATUS layout (correction):** PIC18 STATUS bits are `C=0, DC=1, Z=2,
  OV=3, N=4`; bits 7-5 unimplemented. `TO`/`PD` are **RCON** bits
  (`NOT_TO`=bit3, `NOT_PD`=bit2), not STATUS bits. `SLEEP` clears
  `RCON.NOT_PD`/sets `NOT_TO`; `CLRWDT` sets both.
- **POSTDECn exists** (in addition to INDF/PLUSW/PREINC/POSTINC):
  `POSTDEC0..2` at `0xFED/0xFE5/0xFDD`. Implemented with single-access
  semantics (one FSR post-adjust per instruction access).
- **Access Bank size is device-specific:** 0x80 bytes RAM on the 4520
  (`0x00-0x7F` + SFRs `0xF80-0xFFF`); the core derives it from the lowest
  SFR address (`PORTA & 0xFF`), not a hard-coded 0x60.
- **4520 RAM map:** banks 0-5 contiguous `0x000-0x5FF` (1536 bytes).
- **Config-word addressing:** the host `ConfigWord` API truncates
  addresses to `uint16_t`, and the hex loader pairs config *bytes* into
  words (`byteAddr/2`). XML therefore uses `0x180000..0x180007`, arriving
  as `0x0000..0x0007` containing `(CONFIGnL | CONFIGnH<<8)`. No host
  change was needed; extended-linear (type 4) hex records load correctly.
- **`writeReg` watcher timing (important):** `DataSpace::writeReg` emits
  watchers **before** storing the new byte. Any watcher logic that
  re-reads RAM (interrupt globals/priorities) sees the old value.
  `Pic18Core::rawWrite` therefore re-evaluates interrupt globals and
  priorities *after* the store for INTCON/RCON/PIE/IPR writes.
- **TMR3:** implemented as `PicTimer3` (type 830), a `PicTimer16bit`
  clone with T3CON bit names.

## 9. Implementation status (2026-12-31)

Implemented in this tree:
- `src/pic18core.{h,cpp}` — Pic18Core (Mcu8bits subclass), full base ISA
  (75 instructions incl. 2-word CALL/GOTO/MOVFF/LFSR, TBLRD/TBLWT,
  DAW, PUSH/POP, RESET), Access/Banked addressing, FSR0/1/2 indirect
  modes, 31-level HW stack with STKPTR/TOS sync.
- `src/pic18interrupt.{h,cpp}` — dual-vector (word 0x04 high / 0x0C low),
  IPEN/GIEH/GIEL gating, FAST shadow save on high-priority entry.
- `src/piccreator.cpp` — `Pic18` dispatch in createCore/progMemValue/
  newInterrupt. CCP left gated to Pic14/14e (post-v1).
- `src/picconfigword.{h,cpp}` — `PicConfigWord06` (type "06"): FOSC
  (incl. HSPLL x4), WDTEN, MCLRE, XINST log.
- `src/pictimer.{h,cpp}` — `PicTimer0` PIC18 extension (TMR0ON gate +
  T08BIT 8/16-bit switch, both guarded by bit-mask presence so PIC14
  OPTION behaviour is unchanged); `PicTimer3` type 830.
- Device: `pic18F4520.mcu` (core="Pic18"), `pic/pic18_regs.xml`,
  `p18F45x0/p18F4520_{regs,int,perif}.xml`, reuses `packages/40pin`.
  Registered in `pics.xml` (`PIC/p18F`) and `pic.qrc`.
- Ports via existing `PicPort` (`outreg="PORTx,LATx"` pattern); timers
  TMR0 (800), TMR1 (160), TMR2 (820), TMR3 (830); WDT type 01 declared.

Verification (headless BatchTest, `simulide -nogui -test <folder>`):
- `resources/PIC/examples/18F4520/18F4520_test1.*` — ALU/flags (with
  MOVFF STATUS capture), MULWF, LFSR/FSR indirect modes, banked access,
  CALL/RETURN, DECFSZ loop, bit ops, MOVFF, TBLRD, conditional branch;
  hand-assembled firmware, expected PORTA from an independent model.
- `18F4520_test2.*` — TMR0 overflow interrupt in IPEN=0 mode.
- `18F4520_test3.*` — IPEN=1: TMR0 high-priority with BSR/W clobber +
  RETFIE FAST shadow restore, TMR2 low-priority flag path.
- All three pass. PIC14 example circuit (16F1826_T0) still loads/runs.
- Firmware generators kept next to the circuits (`make_test1.py`,
  `make_test23.py`); they emit the `.hex` files (incl. config words).

## 10. CCP (post-v1 Phase 6a, implemented)

- `PicCreator::createCcpUnit` now also instantiates for `Pic18`.
  Existing `PicCcpUnit` routing matches the 4520: capture/compare →
  TIMER1, PWM → TIMER2. CCP1 (ECCP1) is bound single-output to P1A/RC2;
  the multi-output ECCP modes (P1B/C/D/E) and the `CCP2MX` pin mux
  (CCP2 is bound to RC1) are not implemented. `ECCP1AS`/`PWM1CON`
  auto-shutdown not implemented.
- `PicCcpUnit::setup()` now calls subunit `setup()` (DCxB duty bits,
  GO/DONE bit) — previously never called for any PIC core.
- `PicOcUnit::configure()` / `PicPwmUnit::configure()` now schedule the
  first match event on enable (previously, if CCPRx was written before
  CCPxCON, the first match waited for the next timer overflow).
- Device XML adds `<ccpunit>` for CCP1 (PORTC2) and CCP2 (PORTC1), type 00.

Tests (`18F4520_test4..6.*`, generator `make_ccp_tests.py`):
- test4: CCP1 PWM mode (PR2=99, CCPR1L=25) — PWM-match interrupt counter.
- test5: CCP1 compare(set pin, Timer1 match=100) wired RC2→RC1 →
  CCP2 capture rising; captured CCPR2L == 100 exactly.
- test6: CCP1 compare-set polled via PORTC2 read-back.
All pass, together with test1-3 regression.

## 11. MSSP + EUSART + data EEPROM (post-v1 Phase 6b, implemented)

XML-only additions to `p18F4520_perif.xml` (existing modules):
- MSSP1: `PicMssp` + `PicSpi` (SPI master/slave, pins SDO=RC5, SDI=RC4,
  SCK=RC3, SS=RA5) + `PicTwi` (I2C master/slave, SDA=RC4, SCL=RC3).
  SSPM encoding matches the existing mode map exactly. I2C has no
  dedicated functional test yet (construction/interrupt wiring only);
  SPI is loopback-tested.
- EUSART: `PicUsart` (TX=RC6, RX=RC7, SPBRG/SPBRGH, BRGH). No PPS on 4520.
- Data EEPROM: existing `PicEeprom` with single-byte `EEDATA`/`EEADR`
  (addressreg low byte only). Flash access (`EEPGD=1`) still returns
  early in the module (not implemented).

Tests (`18F4520_test7..9.*`, generator `make_mssp_tests.py`):
- test7: SPI master loopback (SDO wired to SDI), send 0x5C, SSPIF poll.
- test8: USART async loopback (TX wired to RX), send 0x5A, RCIF poll.
- test9: EEPROM write 0xA6 @0x55 (WREN, then 55/AA/WR as in
  the datasheet, 5 ms write),
  read back via RD; TestUnit period lengthened to 8 ms for the write.
All 9 tests (test1-9) pass; PIC14 EEPROM example still loads/runs.

## 12. ADC (implemented)

- New `PicAdc18` (ADC type 30) in `picadc.{h,cpp}`:
  ADCON0 = ADON, GO/DONE, CHS3:0; ADCON1 = PCFG3:0 (analog table per
  DS39631 Register 19-2), VCFG1:0 (VREF- = AN2 / VSS, VREF+ = AN3 / VDD);
  ADCON2 = ADCS2:0 (FOSC/2,8,32,FRC,4,16,64,FRC), ACQT (ignored: no
  acquisition-time model), ADFM (left/right justify).
- `<adc>` bound in `p18F4520_perif.xml` on AN0–AN12 (RA0-A3, RA5, RE0-2,
  RB0-4) with VREF pins RA3/RA2. The `GO/DONE` bit alias is needed by
  `PicAdc::setup()`.
- Test `18F4520_test10`: 2.5 V on AN0 (Voltage Source, via a Node),
  left-justified ADRESH expected 0x7F (2.5/5 * 255 = 127.5 truncated).
- Bugs found and fixed while doing this: see `pic18-bug-report.md`
  (BUG-4 GO/DONE alias, BUG-5 ADCS prescaler order).
- Not implemented: acquisition time (ACQT), ADC interrupt timing
  details beyond "raise at end of conversion", ADCON1 PCFG POR defaults
  depending on PBADEN.

## 13. Comparators + CVREF (implemented)

- New `PicComp18` (comparator type 40) in `piccomparator.{h,cpp}`, one
  object per comparator (`COMP1`, `COMP2`), both sharing CMCON and
  CVRCON through `configregsA/B`. Interrupt: `CM` (CMIE/CMIF).
- CM2:0 modes follow DS39631 Figure 20-1: 001 C1 + output RA4;
  010/011 two independent (011 with outputs RA4/RA5); 100/101 two
  common-reference with RA3 as shared VIN+ (101 with outputs); 110 four
  inputs multiplexed, VIN+ = CVREF, CIS swaps VIN- to RA3/RA2; 000/111 off.
- C1INV/C2INV invert the output; C1OUT/C2OUT are written through
  `m_regOverride` (CMCON watchers run before the store, so the output
  bit must be part of the override value).
- CVREF: CVRR=1 `VRSRC*CVR/24`, CVRR=0 `VRSRC/4 + VRSRC*CVR/32`;
  VRSRC = VDD, or VREF+ - VREF- when CVRSS=1 (recomputed when the
  comparator inputs change, not on VREF pin changes alone).
- Not implemented: CVROE (CVREF output on RA2), comparator output
  timing/response delays, sleep behaviour of CMIF.
- Tests: `18F4520_test11` (CVREF level/range, CIS mode 110, C1INV
  inversion, expect 0x05) and `18F4520_test12` (mode 001 output pin RA4
  following RA3, expect 0x81). Mutated expected values fail as expected.
- Bug found while doing it: BUG-6 in `pic18-bug-report.md`.

## 14. Sibling device: PIC18F4620

Same core and 40-pin peripheral set as the 4520. Differences are memory:
64 Kbyte flash (`prog="32768"`), 3968 bytes RAM (`0x000-0xF7F`,
`p18F4620_ram.xml`), 1024-byte EEPROM (`EEADRH` at `0xFAA`, addressreg
`EEADR,EEADRH`). FAST shadow context lives in `Pic18Core`, not in data
memory, so bank 15 RAM does not collide with it.

Smoke: the 4520 core test hex runs on a `p18F4620` circuit (same pinout).

Not a separate module on the 4520/4620: there is no FVR. ADC VREF pins
and comparator CVREF are already implemented.

Still post-v1: PSP, HLVD, ECCP multi-output
modes + auto-shutdown, CCP2MX mux, I2C functional test, XINST, sibling
devices (18F4620, 18F45K20/25K22, USB parts).

#!/usr/bin/env python3
"""Hand assembler + independent flag model for PIC18F4520 smoke/behaviour test.
Emits test.hex (code + config words) and prints expected PORTA (LATA) value.
Registers used (access bank a=0 unless noted):
  acc=0x20 tmp=0x21 tmp2=0x22 cnt=0x23 iters=0x24 bits=0x25 res=0x26
  TRISA=0x92 LATA=0x89 TBLPTRL=0xF6 TBLPTRH=0xF7 TBLPTRU=0xF8 TABLAT=0xF5
  POSTINC0=0xEE PLUSW0=0xEB PREINC0=0xEC INDF1=0xE7 FSR1H=0xE2
"""
words = []          # list of 16-bit instruction words (word-addressed)
labels = {}
fixups = []         # (index, kind, label)

def emit(w): words.append(w & 0xFFFF)
def lab(name): labels[name] = len(words)
def org(word_addr):
    while len(words) < word_addr: emit(0x0000)
    assert len(words) == word_addr

# encodings
def MOVLW(k): emit(0x0E00 | (k & 0xFF))
def MOVWF(f, a=0): emit(0x6E00 | (a << 8) | f)
def MOVF(f, d, a=0): emit(0x5000 | (d << 9) | (a << 8) | f)
def CLRF(f, a=0): emit(0x6A00 | (a << 8) | f)
def ADDWF(f, d, a=0): emit(0x2400 | (d << 9) | (a << 8) | f)
def ADDLW(k): emit(0x0F00 | (k & 0xFF))
def SUBLW(k): emit(0x0800 | (k & 0xFF))
def IORLW(k): emit(0x0900 | (k & 0xFF))
def ANDLW(k): emit(0x0B00 | (k & 0xFF))
def MULWF(f, a=0): emit(0x0200 | (a << 8) | f)
def INCF(f, d, a=0): emit(0x2800 | (d << 9) | (a << 8) | f)
def DECFSZ(f, d, a=0): emit(0x2C00 | (d << 9) | (a << 8) | f)
def BSF(f, b, a=0): emit(0x8000 | (b << 9) | (a << 8) | f)
def BCF(f, b, a=0): emit(0x9000 | (b << 9) | (a << 8) | f)
def BTG(f, b, a=0): emit(0x7000 | (b << 9) | (a << 8) | f)
def BTFSC(f, b, a=0): emit(0xB000 | (b << 9) | (a << 8) | f)
def MOVLB(k): emit(0x0100 | (k & 0x0F))
def LFSR(n, k):
    emit(0xEE00 | (n << 4) | ((k >> 8) & 0xF)); emit(0xF000 | (k & 0xFF))
def CALL(name):
    fixups.append((len(words), 'call', name)); emit(0xEC00); emit(0xF000)
def GOTO(name):
    fixups.append((len(words), 'goto', name)); emit(0xEF00); emit(0xF000)
def BRA(name):
    fixups.append((len(words), 'bra', name)); emit(0xD000)
def BZ(name):
    fixups.append((len(words), 'bra8', name)); emit(0xE000)
def MOVFF(src, dst):
    emit(0xC000 | (src & 0xFFF)); emit(0xF000 | (dst & 0xFFF))
def RETURN(): emit(0x0012)
def TBLRD_STAR(): emit(0x0008)

ACC, TMP, TMP2, CNT, ITERS, BITS, RES, SFLG = 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27
TRISA, LATA = 0x92, 0x89
TBLPTRL, TBLPTRH, TBLPTRU, TABLAT = 0xF6, 0xF7, 0xF8, 0xF5
POSTINC0, PLUSW0, PREINC0, INDF1 = 0xEE, 0xEB, 0xEC, 0xE7
FSR1H = 0xE2
PRODL, PRODH = 0xF3, 0xF4     # access f: 0x73, 0x74 with a=0 -> 0xF73? NO: use MOVF with a=0 f=0x73 translates 0xF73 wrong.
# Access-bank SFRs >=0x80: f = addr & 0xFF, a=0. So PRODL f=0xF3, PRODH f=0xF4.
PRODL, PRODH = 0xF3, 0xF4

def fold(reg):  # acc += reg  (ADDWF reg,F,0 with W=reg? need W=reg value: MOVF reg,W then ADDWF acc,F)
    MOVF(reg, 0); ADDWF(ACC, 1)

# ---------------- program ----------------
MOVLW(0x00); MOVWF(TRISA)       # PORTA outputs
CLRF(ACC); CLRF(TMP); CLRF(TMP2); CLRF(CNT); CLRF(ITERS); CLRF(BITS); CLRF(RES); CLRF(SFLG)

def captureFlags():             # MOVFF STATUS -> SFLG (no flag side effects)
    MOVFF(0xFD8, SFLG)

# 1) ADDWF tmp = 0x3C + 0x0F
MOVLW(0x3C); MOVWF(TMP)
MOVLW(0x0F); ADDWF(TMP, 1); captureFlags()
fold(TMP); fold(SFLG)

# 2) ADDLW: W = 0xFF + 0x02
MOVLW(0xFF); ADDLW(0x02); captureFlags(); MOVWF(TMP2); fold(TMP2); fold(SFLG)

# 3) SUBLW: W = 0x30 - 0x10
MOVLW(0x10); SUBLW(0x30); captureFlags(); MOVWF(TMP2); fold(TMP2); fold(SFLG)

# 4) MULWF: 0x11 * 0x22 = 0x0242
MOVLW(0x22); MOVWF(TMP)
MOVLW(0x11); MULWF(TMP)
fold(PRODL); fold(PRODH)

# 5) LFSR0 + POSTINC0/PLUSW0/PREINC0
LFSR(0, 0x120)
MOVLW(0xA5); MOVWF(POSTINC0)    # [0x120]=A5, FSR0 -> 0x121
MOVLW(0xFF); MOVF(PLUSW0, 0)    # W = [FSR0-1] = A5
MOVWF(TMP2); fold(TMP2)         # FSR0 still 0x121
LFSR(0, 0x11F)
MOVF(PREINC0, 0)                # FSR0 -> 0x120, W = A5
MOVWF(TMP2); fold(TMP2)

# 6) Banked access bank2
MOVLB(2); MOVLW(0x77); MOVWF(0x30, 1)
MOVLB(0); MOVF(0x30, 0, 1); MOVWF(TMP2); fold(TMP2)   # bank0 -> 0
MOVLB(2); MOVF(0x30, 0, 1); MOVWF(TMP2); fold(TMP2)   # bank2 -> 0x77
MOVLB(0)

# 7) CALL sub: INCF tmp2 preset 0x41 -> 0x42
MOVLW(0x41); MOVWF(TMP2)
CALL('sub1'); fold(TMP2)

# 8) DECFSZ loop x3
MOVLW(3); MOVWF(CNT)
lab('loop1'); INCF(ITERS, 1); DECFSZ(CNT, 1); BRA('loop1')
fold(ITERS); fold(CNT)

# 9) Bit ops on BITS
BSF(BITS, 3); BCF(BITS, 1); BTG(BITS, 7)   # 0x88
fold(BITS)
BTFSC(BITS, 3, 0)                          # bit3 set -> no skip
MOVLW(0x11); MOVWF(RES); fold(RES)         # RES=0x11 (not skipped)

# 10) MOVFF tmp(0x021) -> 0x130 ; read back via INDF1
MOVFF(0x021, 0x130)
LFSR(1, 0x130); MOVF(INDF1, 0); MOVWF(TMP2); fold(TMP2)

# 11) TBLRD* at ptr 0 -> TABLAT = low byte of word0 (= MOVLW 0x00 = 0x0E00 -> 0x00)
MOVLW(0); MOVWF(TBLPTRL); MOVLW(0); MOVWF(TBLPTRH); MOVLW(0); MOVWF(TBLPTRU)
TBLRD_STAR()
MOVF(TABLAT, 0); MOVWF(TMP2); fold(TMP2)

# 12) BZ taken: SUBLW 0x10 with W=0x10 -> Z=1, skip MOVLW 0xEE via BZ +1 word
MOVLW(0x10); SUBLW(0x10)
BZ('taken')
MOVLW(0xEE)
lab('taken'); MOVWF(RES); fold(RES)        # RES = W = 0

# done: LATA = acc, spin
MOVF(ACC, 0); MOVWF(LATA)
lab('spin'); BRA('spin')

lab('sub1'); MOVLW(0x01); ADDWF(TMP2, 1); RETURN()

for idx, kind, name in fixups:
    t = labels[name]
    if kind == 'call':
        words[idx] = 0xEC00 | (t & 0xFF); words[idx+1] = 0xF000 | ((t >> 8) & 0xFFF)
    elif kind == 'goto':
        words[idx] = 0xEF00 | (t & 0xFF); words[idx+1] = 0xF000 | ((t >> 8) & 0xFFF)
    elif kind == 'bra':
        off = t - (idx + 1); assert -1024 <= off < 1024
        words[idx] = 0xD000 | (off & 0x7FF)
    elif kind == 'bra8':
        off = t - (idx + 1); assert -128 <= off < 128
        words[idx] = 0xE000 | (off & 0xFF)

# ---------------- independent model of the folded checksum ----------------
def flags_add(a, b, cy=0):
    r = a + b + cy; res = r & 0xFF
    ov = (a ^ res) & (b ^ res) & 0x80 if cy == 0 else None
    sr = (a if a < 128 else a - 256) + (b if b < 128 else b - 256) + cy
    ov = 1 if (sr > 127 or sr < -128) else 0
    return res, (1 if r > 0xFF else 0) | (2 if ((a & 15) + (b & 15) + cy) > 15 else 0) \
        | (4 if res == 0 else 0) | (8 if ov else 0) | (16 if res & 0x80 else 0)
def flags_sub(a, b, bw=0):
    r = a - b - bw; res = r & 0xFF
    sr = (a if a < 128 else a - 256) - (b if b < 128 else b - 256) - bw
    ov = 1 if (sr > 127 or sr < -128) else 0
    dc = 1 if ((a & 15) - (b & 15) - bw) >= 0 else 0
    return res, (1 if r >= 0 else 0) | (dc << 1) | (4 if res == 0 else 0) | (ov << 3) | (16 if res & 0x80 else 0)

acc = 0
def foldv(v): 
    global acc; acc = (acc + v) & 0xFF

r, s = flags_add(0x3C, 0x0F); foldv(r); foldv(s)            # 1
r, s = flags_add(0xFF, 0x02); foldv(r); foldv(s)            # 2
r, s = flags_sub(0x30, 0x10); foldv(r); foldv(s)            # 3
foldv((0x11 * 0x22) & 0xFF); foldv((0x11 * 0x22) >> 8)      # 4
foldv(0xA5); foldv(0xA5)                                    # 5
foldv(0x00); foldv(0x77)                                    # 6
foldv(0x42)                                                 # 7
foldv(3); foldv(0)                                          # 8
foldv(0x88)                                                 # 9 bits
foldv(0x11)                                                 # 9 res
foldv(0x22)  # 10 MOVFF tmp (0x22, overwritten in step 4)
foldv(words[0] & 0xFF)                                      # 11 TBLRD low byte word0
foldv(0x00)                                                 # 12 RES=0
print("EXPECTED_PORTA=%02X (%d)" % (acc, acc))

# ---------------- Intel HEX with checksum ----------------
def hexrec(addr, rectype, data):
    body = [len(data), (addr >> 8) & 0xFF, addr & 0xFF, rectype] + list(data)
    chk = (-sum(body)) & 0xFF
    return ":" + "".join("%02X" % b for b in body) + "%02X" % chk

lines = []
# code bytes little-endian, byte addr = word*2, 16 bytes/line
byts = []
for wd in words: byts += [wd & 0xFF, (wd >> 8) & 0xFF]
for i in range(0, len(byts), 16):
    chunk = byts[i:i+16]
    lines.append(hexrec(i, 0, chunk))
# config at 0x300000: use extended linear address record type 04
lines.append(hexrec(0, 4, [0x00, 0x30]))                      # base 0x00300000
cfg = [0xFF, 0x08,   # CONFIG1L, CONFIG1H (HSPLL)
       0x1F, 0x0E,   # CONFIG2L, CONFIG2H (WDT off, ps=128)
       0xFF, 0x83,   # unused, CONFIG3H (MCLRE=1)
       0x81, 0xFF]   # CONFIG4L (DEBUG=1,XINST=0,LVP=0,STVREN=1), CONFIG4H
lines.append(hexrec(0x0000, 0, cfg))
lines.append(":00000001FF")
open("18F4520_test1.hex", "w").write("\n".join(lines) + "\n")
print("words=%d hex written" % len(words))

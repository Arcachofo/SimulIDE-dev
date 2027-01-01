#!/usr/bin/env python3
"""Test2: TMR0 overflow interrupt, IPEN=0 compat mode, counter capped at 40 -> PORTA=0x28.
   Test3: IPEN=1: TMR0 high-priority (FAST shadow restore of W/BSR) +
          TMR2 low-priority flag; final PORTA=0xA5 iff both work."""
import os

class Asm:
    def __init__(self):
        self.words = []; self.labels = {}; self.fixups = []
    def emit(self, w): self.words.append(w & 0xFFFF)
    def lab(self, n): self.labels[n] = len(self.words)
    def org(self, a):
        while len(self.words) < a: self.emit(0)
        assert len(self.words) == a
    # encodings
    def MOVLW(self,k): self.emit(0x0E00|(k&0xFF))
    def MOVWF(self,f,a=0): self.emit(0x6E00|(a<<8)|f)
    def MOVF(self,f,d,a=0): self.emit(0x5000|(d<<9)|(a<<8)|f)
    def CLRF(self,f,a=0): self.emit(0x6A00|(a<<8)|f)
    def INCF(self,f,d,a=0): self.emit(0x2800|(d<<9)|(a<<8)|f)
    def BSF(self,f,b,a=0): self.emit(0x8000|(b<<9)|(a<<8)|f)
    def BCF(self,f,b,a=0): self.emit(0x9000|(b<<9)|(a<<8)|f)
    def ADDLW(self,k): self.emit(0x0F00|(k&0xFF))
    def XORLW(self,k): self.emit(0x0A00|(k&0xFF))
    def CPFSEQ(self,f,a=0): self.emit(0x6200|(a<<8)|f)
    def TSTFSZ(self,f,a=0): self.emit(0x6600|(a<<8)|f)
    def MOVLB(self,k): self.emit(0x0100|(k&0x0F))
    def LFSR(self,n,k): self.emit(0xEE00|(n<<4)|((k>>8)&0xF)); self.emit(0xF000|(k&0xFF))
    def GOTO(self,n): self.fixups.append((len(self.words),'goto',n)); self.emit(0xEF00); self.emit(0xF000)
    def BRA(self,n): self.fixups.append((len(self.words),'bra',n)); self.emit(0xD000)
    def BNZ(self,n): self.fixups.append((len(self.words),'bra8z',n)); self.emit(0xE100)
    def RETURN(self): self.emit(0x0012)
    def RETFIE(self,s=0): self.emit(0x0010|s)
    def NOP(self): self.emit(0)
    def resolve(self):
        for idx,kind,name in self.fixups:
            t = self.labels[name]
            if kind=='goto':
                self.words[idx]=0xEF00|(t&0xFF); self.words[idx+1]=0xF000|((t>>8)&0xFFF)
            elif kind=='bra':
                off=t-(idx+1); assert -1024<=off<1024; self.words[idx]=0xD000|(off&0x7FF)
            elif kind=='bra8z':
                off=t-(idx+1); assert -128<=off<128; self.words[idx]=0xE100|(off&0xFF)

def hexrec(addr, rt, data):
    body=[len(data),(addr>>8)&0xFF,addr&0xFF,rt]+list(data)
    chk=(-sum(body))&0xFF
    return ":"+ "".join("%02X"%b for b in body)+"%02X"%chk

def write_hex(path, words):
    lines=[]; byts=[]
    for wd in words: byts+=[wd&0xFF,(wd>>8)&0xFF]
    for i in range(0,len(byts),16): lines.append(hexrec(i,0,byts[i:i+16]))
    lines.append(hexrec(0,4,[0x00,0x30]))
    cfg=[0xFF,0x08, 0x1F,0x0E, 0xFF,0x83, 0x81,0xFF]
    lines.append(hexrec(0,0,cfg))
    lines.append(":00000001FF")
    open(path,"w").write("\n".join(lines)+"\n")

TRISA,LATA = 0x92,0x89
INTCON,INTCON2,PIR1,PIE1 = 0xF2,0xF1,0x9E,0x9D
T0CON,T2CON,PR2,RCON = 0xD5,0xCA,0xCB,0xD0

# ---------------- Test2: TMR0 IPEN=0 ----------------
a = Asm()
a.GOTO('main')
a.org(4)                       # high (only) vector word 4
a.INCF(0x20,1)                 # CNT++ (access)
a.MOVLW(40)
a.emit(0x6400|0x20)            # CPFSGT CNT,0: skip next if CNT>40
a.BRA('wr')
a.MOVLW(40); a.MOVWF(0x20)
a.lab('wr'); a.MOVF(0x20,0); a.MOVWF(LATA)
a.BCF(INTCON,2)                # TMR0IF
a.RETFIE(0)
a.org(16)
a.lab('main')
a.MOVLW(0); a.MOVWF(TRISA)
a.MOVLW(0x28); a.MOVWF(0x20)   # CNT preset? no - start 0: (removed below)
# NOTE preset above is wrong for counting from 0; fix by clearing:
a.CLRF(0x20)
a.MOVLW(0xC8); a.MOVWF(T0CON)  # TMR0ON=1,T08BIT=1,PSA=1 (prescaler->WDT, TMR0 1:1)
a.MOVLW(0xA0); a.MOVWF(INTCON) # TMR0IE(bit5)+GIEH(bit7); IPEN=0 default
a.lab('spin2'); a.BRA('spin2')
a.resolve()
pass
write_hex('18F4520_test2.hex', a.words)
print("test2 words", len(a.words))

# ---------------- Test3: IPEN=1, TMR0 high FAST + TMR2 low ----------------
b = Asm()
b.GOTO('main')
b.org(4)                       # high vector
b.MOVLW(0x00)                  # clobber W
b.MOVLB(3)                     # clobber BSR
b.ADDLW(0xFF)                  # clobber flags
b.BCF(INTCON,2)                # TMR0IF
b.RETFIE(1)                    # FAST: restore shadow W/STATUS/BSR
b.org(12)                      # low vector (word 0xC = byte 0x18)
b.INCF(0x31,1)                 # TMR2CNT++ (access bank)
b.BCF(PIR1,1)                  # TMR2IF
b.RETFIE(0)
b.org(16)
b.lab('main')
b.MOVLW(0); b.MOVWF(TRISA)
b.CLRF(0x30); b.CLRF(0x31)
b.MOVLW(99); b.MOVWF(PR2)
b.MOVLW(0x04); b.MOVWF(T2CON)  # TMR2ON, prescaler 1, postscale 1
b.BSF(PIE1,1)                  # TMR2IE
b.BSF(INTCON2,2)               # TMR0IP = 1 (high)
b.BCF(0x9F,1)                  # IPR1: TMR2IP = 0 (low), reset value is 1
b.BSF(RCON,7)                  # IPEN = 1
b.MOVLW(0xC8); b.MOVWF(T0CON)  # TMR0 on, 8-bit, PSA=1 -> 25.6us ovf
b.MOVLW(0xE0); b.MOVWF(INTCON) # GIEH|GIEL|TMR0IE
b.MOVLB(0)
b.lab('loop3')
b.INCF(0x30,1,1)               # CNT++ banked (BSR must be 0)
b.MOVF(0x30,0,1)
b.XORLW(40)
b.BNZ('loop3')
b.MOVLB(0)
b.MOVF(0x30,0,1)               # CNT in bank0 iff BSR restored correctly
b.XORLW(40)
b.BNZ('fail')
b.TSTFSZ(0x31)                 # TMR2CNT != 0 ?
b.BRA('pass')                  # (skipped when zero -> falls to fail)
b.lab('fail'); b.MOVLW(0xEE); b.MOVWF(LATA); b.lab('spin3f'); b.BRA('spin3f')
b.lab('pass'); b.MOVLW(0xA5); b.MOVWF(LATA); b.lab('spin3p'); b.BRA('spin3p')
b.resolve()
pass
write_hex('18F4520_test3.hex', b.words)
print("test3 words", len(b.words))

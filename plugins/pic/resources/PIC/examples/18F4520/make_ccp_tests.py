#!/usr/bin/env python3
"""CCP tests for PIC18F4520: test4 PWM interrupt, test5 capture, test6 compare-set poll."""
import os

class Asm:
    def __init__(self):
        self.words=[]; self.labels={}; self.fixups=[]
    def emit(self,w): self.words.append(w&0xFFFF)
    def lab(self,n): self.labels[n]=len(self.words)
    def org(self,a):
        while len(self.words)<a: self.emit(0)
        assert len(self.words)==a
    def MOVLW(self,k): self.emit(0x0E00|(k&0xFF))
    def MOVWF(self,f,a=0): self.emit(0x6E00|(a<<8)|f)
    def MOVF(self,f,d,a=0): self.emit(0x5000|(d<<9)|(a<<8)|f)
    def CLRF(self,f,a=0): self.emit(0x6A00|(a<<8)|f)
    def INCF(self,f,d,a=0): self.emit(0x2800|(d<<9)|(a<<8)|f)
    def BSF(self,f,b,a=0): self.emit(0x8000|(b<<9)|(a<<8)|f)
    def BCF(self,f,b,a=0): self.emit(0x9000|(b<<9)|(a<<8)|f)
    def BTFSS(self,f,b,a=0): self.emit(0xA000|(b<<9)|(a<<8)|f)
    def BTFSC(self,f,b,a=0): self.emit(0xB000|(b<<9)|(a<<8)|f)
    def CPFSGT(self,f,a=0): self.emit(0x6400|(a<<8)|f)
    def GOTO(self,n): self.fixups.append((len(self.words),'goto',n)); self.emit(0xEF00); self.emit(0xF000)
    def BRA(self,n): self.fixups.append((len(self.words),'bra',n)); self.emit(0xD000)
    def RETFIE(self,s=0): self.emit(0x0010|s)
    def resolve(self):
        for idx,kind,name in self.fixups:
            t=self.labels[name]
            if kind=='goto': self.words[idx]=0xEF00|(t&0xFF); self.words[idx+1]=0xF000|((t>>8)&0xFFF)
            elif kind=='bra':
                off=t-(idx+1); assert -1024<=off<1024; self.words[idx]=0xD000|(off&0x7FF)

def hexrec(addr,rt,data):
    body=[len(data),(addr>>8)&0xFF,addr&0xFF,rt]+list(data)
    return ":"+ "".join("%02X"%b for b in body)+"%02X"%((-sum(body))&0xFF)
def write_hex(path,words):
    lines=[]; byts=[]
    for wd in words: byts+=[wd&0xFF,(wd>>8)&0xFF]
    for i in range(0,len(byts),16): lines.append(hexrec(i,0,byts[i:i+16]))
    lines.append(hexrec(0,4,[0x00,0x30]))
    lines.append(hexrec(0,0,[0xFF,0x08,0x1F,0x0E,0xFF,0x83,0x81,0xFF]))
    lines.append(":00000001FF")
    open(path,"w").write("\n".join(lines)+"\n")

TRISA,TRISC,LATA = 0x92,0x94,0x89
INTCON,PIR1,PIE1,PIE2,PIR2 = 0xF2,0x9E,0x9D,0xA0,0xA1
T0CON = 0xD5
T1CON,T2CON,PR2 = 0xCD,0xCA,0xCB
CCP1CON,CCPR1L,CCPR1H = 0xBD,0xBE,0xBF
CCP2CON,CCPR2L,CCPR2H = 0xBA,0xBB,0xBC
CNT = 0x20

# ---- test4: CCP1 PWM (Timer2), interrupt counter capped at 40 ----
a=Asm()
a.GOTO('main')
a.org(4)
a.INCF(CNT,1); a.MOVLW(40); a.CPFSGT(CNT); a.BRA('wr')
a.MOVLW(40); a.MOVWF(CNT)
a.lab('wr'); a.MOVF(CNT,0); a.MOVWF(LATA)
a.BCF(PIR1,1)          # TMR2IF (CCP1IF is not used in PWM mode)
a.RETFIE(0)
a.org(16)
a.lab('main')
a.MOVLW(0); a.MOVWF(TRISA); a.CLRF(TRISC); a.CLRF(CNT)
a.MOVLW(99); a.MOVWF(PR2)
a.MOVLW(25); a.MOVWF(CCPR1L)
a.MOVLW(0);  a.MOVWF(CCPR1H)
a.MOVLW(0x04); a.MOVWF(T2CON)      # TMR2ON, prescaler 1, postscale 1
a.MOVLW(0x0C); a.MOVWF(CCP1CON)    # PWM mode, DC1B=00 -> duty 25/100
a.BSF(PIE1,1)                      # TMR2IE
a.MOVLW(0xC0); a.MOVWF(INTCON)     # GIE, PEIE (IPEN=0)
a.lab('spin'); a.BRA('spin')
a.resolve()
pass
write_hex('18F4520_test4.hex',a.words)
print("test4 ok")

# ---- test5: CCP1 compare-set (Timer1) -> wire RC2-RC1 -> CCP2 capture rising ----
b=Asm()
b.GOTO('main')
b.org(4)
b.BTFSS(PIR2,0); b.BRA('nocap')    # CCP2IF?
b.MOVF(CCPR2L,0); b.MOVWF(LATA)    # captured low byte -> PORTA
b.BCF(PIR2,0); b.BCF(PIR1,2)
b.RETFIE(0)
b.lab('nocap'); b.BCF(PIR1,2); b.RETFIE(0)
b.org(16)
b.lab('main')
b.MOVLW(0); b.MOVWF(TRISA)
b.MOVLW(0x02); b.MOVWF(TRISC)      # RC2 out (CCP1), RC1 in (CCP2)
b.MOVLW(0x01); b.MOVWF(T1CON)      # TMR1ON, internal, prescaler 1
b.MOVLW(100); b.MOVWF(CCPR1L)
b.MOVLW(0); b.MOVWF(CCPR1H)
b.MOVLW(0x08); b.MOVWF(CCP1CON)    # compare: set pin on match
b.MOVLW(0x05); b.MOVWF(CCP2CON)    # capture: rising edge every
b.BSF(PIE1,2); b.BSF(PIE2,0)       # CCP1IE, CCP2IE
b.MOVLW(0xC0); b.MOVWF(INTCON)     # GIE, PEIE
b.lab('spin'); b.BRA('spin')
b.resolve()
pass
write_hex('18F4520_test5.hex',b.words)
print("test5 ok")

# ---- test6: CCP1 compare-set poll PORTC2 -> LATA=0xA5 ----
c=Asm()
c.GOTO('main')
c.org(16)
c.lab('main')
c.MOVLW(0); c.MOVWF(TRISA)
c.CLRF(TRISC)                      # RC2 output
c.MOVLW(0x01); c.MOVWF(T1CON)
c.MOVLW(100); c.MOVWF(CCPR1L)
c.MOVLW(0); c.MOVWF(CCPR1H)
c.MOVLW(0x08); c.MOVWF(CCP1CON)    # compare set
c.lab('poll'); c.BTFSS(0x82,2); c.BRA('poll')   # PORTC access f=0x82, bit2
c.MOVLW(0xA5); c.MOVWF(LATA)
c.lab('spin'); c.BRA('spin')
c.resolve()
pass
write_hex('18F4520_test6.hex',c.words)
print("test6 ok")

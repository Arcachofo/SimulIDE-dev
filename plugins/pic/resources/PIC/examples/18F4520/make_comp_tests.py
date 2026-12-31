#!/usr/bin/env python3
"""Test11: comparator 1 mode 110 (VIN+ = CVREF), CVRCON range/level, C1INV.
   Input RA0 = 2.5 V (voltage source). Result bits -> PORTA.
   Expect: phase1 CVREF 3.125 V > 2.5 -> C1OUT=1 (bit0)
           phase2 CVREF 1.667 V < 2.5 -> C1OUT=0 (bit1)
           phase3 same, C1INV=1      -> C1OUT=1 (bit2)     => 0x05
Test12: comparator 1 mode 001 (VIN+ = RA3, output on RA4).
   RA3 driven high -> comparator output pin RA4 high (phase A, bit7).
   RA3 driven low  -> RA4 low (phase B, bit6 stays 0).
   => 0x81 (bit0 = RA0 driven high as in test10).
"""
import os
exec(open('make_ccp_tests.py').read().split("# ---- test4")[0])

TRISA, LATA = 0x92, 0x89
Asm.IORLW = lambda self, k: self.emit(0x0900 | (k & 0xFF))
CMCON, CVRCON = 0xB4, 0xB5
RES = 0x20

# ---- test11 ----
a = Asm()
a.GOTO('main'); a.org(16)
a.lab('main')
a.MOVLW(0x01); a.MOVWF(TRISA)          # RA0 input (VIN- of C1), others output
a.CLRF(RES)
a.MOVLW(0xAF); a.MOVWF(CVRCON)         # CVREN|CVRR|CVR=15 -> 3.125 V
a.MOVLW(0x06); a.MOVWF(CMCON)          # CM=110, CIS=0, no inversion
a.BTFSC(CMCON, 6); a.BSF(RES, 0)       # phase1: C1OUT expect 1
a.MOVLW(0xA8); a.MOVWF(CVRCON)         # CVR=8 -> 1.667 V
a.BTFSC(CMCON, 6); a.BSF(RES, 1)       # phase2: C1OUT expect 0
a.MOVLW(0x16); a.MOVWF(CMCON)          # CM=110, C1INV=1
a.BTFSC(CMCON, 6); a.BSF(RES, 2)       # phase3: C1OUT expect 1 (inverted)
a.MOVLW(0x00); a.MOVWF(TRISA)          # all outputs
a.MOVF(RES, 0); a.MOVWF(LATA)
a.lab('spin'); a.BRA('spin')
a.resolve()
pass
write_hex('18F4520_test11.hex', a.words)
print("test11 ok")

# ---- test12 ----
b = Asm()
b.GOTO('main'); b.org(16)
b.lab('main')
b.MOVLW(0x01); b.MOVWF(TRISA)          # RA0 input, rest outputs
b.CLRF(RES)
b.MOVLW(0x08); b.MOVWF(LATA)           # RA3 high (VIN+ of C1)
b.MOVLW(0x01); b.MOVWF(CMCON)          # CM=001: C1 with output on RA4
b.BTFSC(CMCON, 6); b.BSF(RES, 7)       # phase A: C1OUT expect 1
b.CLRF(LATA)                           # RA3 low
b.BTFSC(CMCON, 6); b.BSF(RES, 6)       # phase B: C1OUT expect 0
b.MOVF(RES, 0); b.IORLW(0x01); b.MOVWF(LATA)   # RA0 driven high, as in test10
b.MOVLW(0x00); b.MOVWF(TRISA)
b.lab('spin'); b.BRA('spin')
b.resolve()
pass
write_hex('18F4520_test12.hex', b.words)
print("test12 ok")

#!/usr/bin/env python3
"""Test10: ADC AN0 conversion, 2.5V in -> ADRESH (left-justified) = 0x7F -> PORTA."""
import os, sys
exec(open('make_ccp_tests.py').read().split("# ---- test4")[0])

TRISA,LATA = 0x92,0x89
ADCON0,ADCON1,ADCON2,ADRESH = 0xC2,0xC1,0xC0,0xC4

a=Asm()
a.GOTO('main'); a.org(16)
a.lab('main')
a.MOVLW(0x01); a.MOVWF(TRISA)       # RA0/AN0 input, others output
a.MOVLW(0x00); a.MOVWF(ADCON1)      # PCFG=0 all analog, VREF+ = VDD, VREF- = VSS
a.MOVLW(0x02); a.MOVWF(ADCON2)      # ADFM=0 left-justified, ADCS=010 FOSC/8
a.MOVLW(0x01); a.MOVWF(ADCON0)      # CHS=0 (AN0), ADON=1
a.BSF(ADCON0,1)                     # GO/DONE
a.lab('poll'); a.BTFSC(ADCON0,1); a.BRA('poll')   # wait GO=0
a.MOVF(ADRESH,0); a.MOVWF(LATA)
a.CLRF(TRISA)                       # RA0 -> output (drive result bit0)
a.lab('spin'); a.BRA('spin')
a.resolve()
pass
write_hex('18F4520_test10.hex',a.words)
print("test10 ok")

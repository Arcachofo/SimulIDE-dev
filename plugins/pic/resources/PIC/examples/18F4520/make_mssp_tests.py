#!/usr/bin/env python3
"""Test7 SPI loopback, Test8 USART loopback, Test9 data EEPROM write/read."""
import os, sys
# reuse Asm/hexrec/write_hex by importing the module would run its scripts; copy minimal here
exec(open('make_ccp_tests.py').read().split("# ---- test4")[0])

TRISA,TRISC,LATA = 0x92,0x94,0x89
INTCON,PIR1 = 0xF2,0x9E
SSPCON1,SSPBUF,SSPSTAT = 0xC6,0xC9,0xC7
TXSTA,RCSTA,TXREG,RCREG,SPBRG = 0xAC,0xAB,0xAD,0xAE,0xAF
EECON1,EECON2,EEDATA,EEADR = 0xA6,0xA7,0xA8,0xA9

# ---- test7: SPI master loopback SDO(RC5) -> SDI(RC4), send 0x5C ----
a=Asm()
a.GOTO('main'); a.org(16)
a.lab('main')
a.MOVLW(0); a.MOVWF(TRISA)
a.MOVLW(0x10); a.MOVWF(TRISC)      # RC4 in (SDI), RC5/RC3 out (SDO/SCK)
a.MOVLW(0x22); a.MOVWF(SSPCON1)    # SSPEN=1, SSPM=0010 SPI master FOSC/64, CKP=0
a.MOVLW(0x5C); a.MOVWF(SSPBUF)
a.lab('poll'); a.BTFSS(PIR1,3); a.BRA('poll')   # SSPIF
a.MOVF(SSPBUF,0); a.MOVWF(LATA)
a.lab('spin'); a.BRA('spin')
a.resolve()
pass
write_hex('18F4520_test7.hex',a.words)
print("test7 ok")

# ---- test8: USART loopback TX(RC6) -> RX(RC7), send 0x5A ----
b=Asm()
b.GOTO('main'); b.org(16)
b.lab('main')
b.MOVLW(0); b.MOVWF(TRISA)
b.MOVLW(0x80); b.MOVWF(TRISC)      # RC7 in (RX), RC6 out (TX)
b.MOVLW(25); b.MOVWF(SPBRG)
b.MOVLW(0x24); b.MOVWF(TXSTA)      # BRGH=1, TXEN=1, async
b.MOVLW(0x90); b.MOVWF(RCSTA)      # SPEN=1, CREN=1
b.MOVLW(0x5A); b.MOVWF(TXREG)
b.lab('poll'); b.BTFSS(PIR1,5); b.BRA('poll')   # RCIF
b.MOVF(RCREG,0); b.MOVWF(LATA)
b.lab('spin'); b.BRA('spin')
b.resolve()
pass
write_hex('18F4520_test8.hex',b.words)
print("test8 ok")

# ---- test9: data EEPROM write 0xA6 @0x55, read back ----
c=Asm()
c.GOTO('main'); c.org(16)
c.lab('main')
c.MOVLW(0); c.MOVWF(TRISA)
c.MOVLW(0x55); c.MOVWF(EEADR)
c.MOVLW(0xA6); c.MOVWF(EEDATA)
c.BSF(EECON1,2)                    # WREN (EECON1 bit2)
c.MOVLW(0x55); c.MOVWF(EECON2)
c.MOVLW(0xAA); c.MOVWF(EECON2)
c.BSF(EECON1,1)                    # WR   (EECON1 bit1)
c.lab('pollw'); c.BTFSC(EECON1,1); c.BRA('pollw')  # loop while WR=1
c.BSF(EECON1,0)                    # RD=1 (EECON1 bit0)
c.MOVF(EEDATA,0); c.MOVWF(LATA)
c.lab('spin'); c.BRA('spin')
c.resolve()
pass
write_hex('18F4520_test9.hex',c.words)
print("test9 ok")

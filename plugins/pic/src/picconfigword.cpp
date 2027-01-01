/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "picconfigword.h"
#include "pic18ccp.h"
#include "picintosc.h"
#include "picwdt.h"
#include "pic18core.h"
#include "simulator.h"
#include "mcupin.h"
#include "e_mcu.h"
#include "mcu.h"


ConfigWord* PicConfigWord::createCfgWord( eMcu* mcu, QString name, QString type ) // Static
{
    if     ( type == "00" ) return new PicConfigWord00( mcu, name ); // 16F88x
    else if( type == "01" ) return new PicConfigWord01( mcu, name ); // 16F62x
    else if( type == "02" ) return new PicConfigWord02( mcu, name ); // 16F87x
    else if( type == "03" ) return new PicConfigWord03( mcu, name ); // 10F20x
    else if( type == "04" ) return new PicConfigWord04( mcu, name ); // 16F182x
    else if( type == "05" ) return new PicConfigWord05( mcu, name ); // 12F50x
    else if( type == "06" ) return new PicConfigWord06( mcu, name ); // 18F4520
    return nullptr;
}

PicConfigWord::PicConfigWord( eMcu* mcu, QString name )
             : ConfigWord( mcu, name )
{
}
PicConfigWord::~PicConfigWord(){}

void PicConfigWord::configClk( uint8_t fosc )
{
    bool ioI = false; // m_CLKIN is IO?
    bool ioO = false; // m_CLKOUT is IO?
    bool clO = false; // m_CLKOUT outputs clock signal?

    QString msg = "      ";
    switch( fosc ) {
        case 0:                   msg +="LP osc:   Crystal OSC2 and OSC1"; break; // Low-power crystal on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 1:                   msg +="XT osc:   Crystal OSC2 and OSC1"; break; // Crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 2:                   msg +="HS osc:   Crystal OSC2 and OSC1"; break; // High-speed crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 3: ioO = true;       msg +="EC:       I/O OSC2, CLKIN OSC1 "; break; // I/O function on RA6/OSC2/CLKOUT, CLKIN on RA7/OSC1/CLKIN
        case 4: ioO = ioI = true; msg +="INTOSCIO: I/O OSC2 and OSC1    "; break; // INTOSCIO osc: I/O function on RA6/OSC2/CLKOUT and on RA7/OSC1/CLKIN
        case 5: clO = ioI = true; msg +="INTOSC:   CLKOUT OSC2, I/O OSC1"; break; // CLKOUT function on RA6/OSC2/CLKOUT pin, I/O function on RA7/OSC1/CLKIN
        case 6: ioO = true;       msg +="RCIO:     I/O OSC2, RC OSC1    "; break; // I/O function on RA6/OSC2/CLKOUT, RC on RA7/OSC1/CLKIN
        case 7: clO = true;       msg +="RC:       CLKOUT OSC2, RC OSC1 "; break; // CLKOUT function on RA6/OSC2/CLKOUT, RC on RA7/OSC1/CLKIN
    }
    qDebug()<<msg;
    if( m_mcu->intOsc() ) m_mcu->intOsc()->configPins( ioI, ioO, clO );
    else qDebug() <<"PicConfigWord::setCfgWord Error: IntOsc does not exist";
}

void PicConfigWord::configWdt( bool wdte )
{
    if( wdte ) m_mcu->component()->enableWdt( true );
    QString msg = wdte ? "Enabled":"Disabled";
    qDebug()<<"      Watchdog:"<< msg;
}

void PicConfigWord::configRst( bool mclr )
{
    if( mclr ) m_mcu->component()->enableRstPin( true );
    QString msg = mclr ? "Enabled":"Disabled";
    qDebug()<<"      MCLR:    "<< msg;
}
//-----------------------------

PicConfigWord00::PicConfigWord00( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord00::~PicConfigWord00(){}

bool PicConfigWord00::setCfgWord( uint16_t addr, uint16_t data )
{
    bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    if( addr == 0x2007 )
    {
        configClk( data & 7 );
        configWdt( data & 1<<3 );
        configRst( data & 1<<5 );
    }
    qDebug()<<"";
    return true;
}

//-----------------------------

PicConfigWord01::PicConfigWord01( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord01::~PicConfigWord01(){}

bool PicConfigWord01::setCfgWord( uint16_t addr, uint16_t data )
{
    bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    if( addr == 0x2007 )
    {
        configClk( (data & 3) | (data & 1<<4)>>2 );
        configWdt( data & 1<<2 );
        configRst( data & 1<<5 );
    }
    qDebug()<<"";
    return true;
}

//-----------------------------

PicConfigWord02::PicConfigWord02( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord02::~PicConfigWord02(){}

bool PicConfigWord02::setCfgWord( uint16_t addr, uint16_t data )
{
    bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    bool clO = false; // m_CLKOUT outputs clock signal?

    if( addr == 0x2007 )
    {
        QString msg = "      ";
        switch( data & 3 ) {
        case 0:             msg +="LP osc:   Crystal OSC2 and OSC1"; break; // Low-power crystal on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 1:             msg +="XT osc:   Crystal OSC2 and OSC1"; break; // Crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 2:             msg +="HS osc:   Crystal OSC2 and OSC1"; break; // High-speed crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
        case 3: clO = true; msg +="RC osc:   CLKOUT OSC2, RC OSC1 "; break; // CLKOUT function on RA6/OSC2/CLKOUT, RC on RA7/OSC1/CLKIN
        }
        qDebug()<<msg;

        if( m_mcu->intOsc() ) m_mcu->intOsc()->configPins( false, clO, clO );
        else qDebug() <<"PicConfigWord02::setCfgWord Error: IntOsc does not exist";

        configWdt( data & 1<<2 );
    }
    qDebug()<<"";
    return true;
}

//-----------------------------

PicConfigWord03::PicConfigWord03( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord03::~PicConfigWord03(){}

bool PicConfigWord03::setCfgWord( uint16_t addr, uint16_t data )
{

/*
p10F2xx:
b0  IOSCFS  IntOsc frequency  0: 4MHz  1: 8MHz
b1  MCPU    MCLR pull-up  0: enabled  1: disabled
b2  WDTE    Watchdog Timer  0: disabled  1: enabled
b3  CP      Code Protection  0: enabled  1: disabled 
b4  MCLRE   MCLR   0: disabled, GP3 is I/O  1: enabled, GP3 is MCLR
*/
    bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    if( addr == 0xfff )
    {
        configWdt( data & 1<<2 );
        configRst( data & 1<<4 );
    }
    qDebug()<<"";
    return true;
}

//-----------------------------

PicConfigWord04::PicConfigWord04( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord04::~PicConfigWord04(){}

bool PicConfigWord04::setCfgWord( uint16_t addr, uint16_t data )
{
    bool ok = ConfigWord::setCfgWord( addr, data ); // Actually a cfg word address?
    if( !ok ) return true;

    McuIntOsc* intOsc = m_mcu->intOsc();
    if( !intOsc ) qDebug() <<"PicConfigWord04::setCfgWord Error: IntOsc does not exist";

    if( addr == 0x8007 ) // Config word 1
    {
        bool clO = (data & 1<<11) == 0; // m_CLKOUT outputs clock signal? CLKOUTEN
        bool ioO = !clO;  // m_CLKOUT is IO?
        bool ioI = false; // m_CLKIN  is IO?

        uint8_t fosc = data & 7;

        QString msg = "      ";
        switch( fosc ) {
            case 0: clO = ioO = false; msg +="LP osc:   Crystal OSC2 and OSC1"; break; // Low-power crystal on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
            case 1: clO = ioO = false; msg +="XT osc:   Crystal OSC2 and OSC1"; break; // Crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
            case 2: clO = ioO = false; msg +="HS osc:   Crystal OSC2 and OSC1"; break; // High-speed crystal/resonator on RA6/OSC2/CLKOUT and RA7/OSC1/CLKIN
            case 3:                    msg +="EC:       CLKIN OSC1           "; break; // CLKIN on RA7/OSC1/CLKIN
            case 4: ioI = true;        msg +="INTOSCIO: I/O OSC1             "; break; // INTOSCIO osc: I/O function on RA7/OSC1/CLKIN
            case 5:                    msg +="ECL:      Ext Clock on OSC1    "; break; // External Clock on RA7/OSC1/CLKIN
            case 6:                    msg +="ECM:      Ext Clock on OSC1    "; break; // External Clock on RA7/OSC1/CLKIN
            case 7:                    msg +="RC:       Ext Clock on OSC1    "; break; // External Clock on RA7/OSC1/CLKIN
        }
        qDebug()<<msg;
        if( intOsc ) intOsc->configPins( ioI, ioO, clO );

        configWdt( data & 1<<4 );
        configRst( data & 1<<6 );
    }
    else if( addr == 0x8008 )  // Config word 2
    {
        bool pllen = data & 1<<8;
        if( pllen ){
            qDebug()<<"      PLL:      Enabled";
            if( intOsc ) intOsc->setMultiplier( 4 );
        }
        else qDebug()<<"      PLL:      Disabled";
    }
    qDebug()<<"";
    return true;
}

//-----------------------------

PicConfigWord05::PicConfigWord05( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
}
PicConfigWord05::~PicConfigWord05(){}

bool PicConfigWord05::setCfgWord( uint16_t addr, uint16_t data )
{
   bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    if( addr == 0xfff )
    {
        uint8_t fosc = data & 3;
        switch( fosc )
        {
            case 0: configClk( 0 ); break; // LP
            case 1: configClk( 1 ); break; // XT
            case 2: configClk( 4 ); break; // IntRC IO
            case 3: configClk( 7 ); break; // RC
        }
        configWdt( data & 1<<2 );
        configRst( data & 1<<4 );
    }
    qDebug()<<"";
    return true;
}

//-----------------------------
// PIC18F4520 (type 06)
// Hex loader pairs config bytes into words: byteAddr/2 = wordAddr.
// Host ConfigWord API truncates addr to uint16_t, so:
//   0x0000 = CONFIG1L | CONFIG1H<<8   (bytes 0x300000/1)
//   0x0001 = CONFIG2L | CONFIG2H<<8   (bytes 0x300002/3)
//   0x0002 = unused   | CONFIG3H<<8   (bytes 0x300004/5)
//   0x0003 = CONFIG4L | CONFIG4H<<8   (bytes 0x300006/7)
//   0x0004..0x0007  = CONFIG5..7 (code-protect, ignored; registered in XML
//                      so the loader does not stop at unregistered words)

PicConfigWord06::PicConfigWord06( eMcu* mcu, QString name )
               : PicConfigWord( mcu, name )
{
    m_ccp2 = nullptr;
}
PicConfigWord06::~PicConfigWord06(){}

bool PicConfigWord06::setCfgWord( uint16_t addr, uint16_t data )
{
    bool ok = ConfigWord::setCfgWord( addr, data );
    if( !ok ) return true;

    McuIntOsc* intOsc = m_mcu->intOsc();

    Pic18Core* core = dynamic_cast<Pic18Core*>( m_mcu->cpu() );
    if( core ) core->setConfigWord( addr, data );

    if( addr == 0x0000 ) // CONFIG1H in high byte: FOSC<3:0> = bits 11-8
    {
        uint8_t fosc = (data >> 8) & 0x0F;
        bool ioI = false; // RA7/OSC1 is general IO
        bool ioO = false; // RA6/OSC2 is general IO
        bool clO = false; // RA6/OSC2 outputs clock
        QString msg = "      ";
        switch( fosc ){
            case 0:  msg += "LP osc:   Crystal OSC2/OSC1"; break;
            case 1:  msg += "XT osc:   Crystal OSC2/OSC1"; break;
            case 2:  msg += "HS osc:   Crystal OSC2/OSC1"; break;
            case 3:  clO = true;       msg += "RC:       CLKOUT on RA6, RC on RA7"; break;
            case 4:  clO = true;       msg += "EC:       CLKOUT on RA6, CLKIN on RA7"; break;
            case 5:  ioO = true;       msg += "ECIO:     I/O on RA6, CLKIN on RA7"; break;
            case 6:  msg += "HSPLL:    Crystal OSC2/OSC1, PLL x4"; break;
            case 7:  ioO = true;       msg += "RCIO:     I/O on RA6, RC on RA7"; break;
            case 8:  ioI = ioO = true; msg += "INTOSCIO: I/O on RA6/RA7"; break;
            case 9:  ioI = true; clO = true; msg += "INTOSC:   CLKOUT RA6, I/O RA7"; break;
            default: clO = true;       msg += "RC:       CLKOUT on RA6, RC on RA7"; break;
        }
        qDebug()<<msg;
        if( intOsc ){
            intOsc->setMultiplier( fosc == 6 ? 4 : 1 );
            intOsc->configPins( ioI, ioO, clO );
        }
    }
    else if( addr == 0x0001 ) // CONFIG2H in high byte: WDTEN = bit0, WDTPS = bits 4-1
    {
        PicWdt18* wdt = dynamic_cast<PicWdt18*>( m_mcu->watchDog() );
        if( wdt ) wdt->setPostscaler( data >> 9 );
        configWdt( (data >> 8) & 0x01 );
    }
    else if( addr == 0x0002 ) // CONFIG3H in high byte: MCLRE = bit7, PBADEN = bit1, CCP2MX = bit0
    {
        if( m_mcu->regExist("ADCON1") ) // Reset value of PCFG bits: PORTB pins are analog or digital
            (*m_mcu->regInfo())["ADCON1"].resetVal = (data & 0x0200) ? 0 : 7;
        configRst( (data >> 8) & 0x80 );
        if( m_ccp2 ) m_ccp2->useAltPin( !(data & 0x0100) ); // CCP2MX
    }
    else if( addr == 0x0003 ) // CONFIG4L in low byte: STVREN = bit0, XINST = bit6 (v1: log only)
    {
        if( core ) core->setStvren( data & 1 );
        if( data & 0x40 ) qDebug()<<"      XINST:    Enabled (not implemented, legacy decode used)";
    }
    qDebug()<<"";
    return true;
}

/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picadc.h"
#include "picvref.h"
#include "picpin.h"
#include "e_mcu.h"
#include "datautils.h"
#include "regwatcher.h"
#include "simulator.h"

PicAdc* PicAdc::createAdc( eMcu* mcu, QString name, int type )
{
    switch( type ){
        case 00: return new PicAdc00( mcu, name ); break;
        case 01: return new PicAdc01( mcu, name ); break;
        case 02: return new PicAdc02( mcu, name ); break;
        case 10: return new PicAdc10( mcu, name ); break;
        case 11: return new PicAdc11( mcu, name ); break;
        case 20: return new PicAdc20( mcu, name ); break;
        case 30: return new PicAdc18( mcu, name ); break; // PIC18F4520
        case 31: return new PicAdc18( mcu, name, true ); break; // PIC18F2520
        default: return nullptr;
   }
}

PicAdc::PicAdc( eMcu* mcu, QString name )
      : McuAdc( mcu, name )
{
}
PicAdc::~PicAdc(){}

void PicAdc::setup()
{
    m_sleepMode = 0xFF;

    m_ADON = getRegBits("ADON", m_mcu );
    m_GODO = getRegBits("GO/DONE", m_mcu );
    m_ADFM = getRegBits("ADFM", m_mcu );

    m_pRefPin = nullptr;
    m_nRefPin = nullptr;
}

void PicAdc::initialize()
{
    McuAdc::initialize();
    if( m_refPin.size() > 0 ) {
        m_pRefPin = m_refPin.at(0);
        if( m_refPin.size() > 1 ) m_nRefPin = m_refPin.at(1);
    }
}

void PicAdc::configureA( uint8_t newADCON0 ) // ADCON0
{
    m_enabled = getRegBitsBool( newADCON0, m_ADON );

    uint8_t prs = getRegBitsVal( newADCON0, m_ADSC );
    setAdcClock( prs );

    m_channel = getRegBitsVal( newADCON0, m_CHS );

    bool convert = getRegBitsBool( newADCON0, m_GODO );
    if( !m_converting && convert ) startConversion();
}

void PicAdc::endConversion()
{
    clearRegBits( m_GODO ); // Clear GO/DONE bit
}

void PicAdc::setAdcClock( uint8_t prs )
{
    m_adcClock = (prs & 3) == 3; // ADCS = x11: own RC oscillator
    if( prs >= m_prescList.size() ) prs &= 3;
    if( m_adcClock ) m_convTime = 4*12*1e6;
    else             m_convTime = m_mcu->psInst()*12*m_prescList[prs]/4; // 12 TAD, TAD in FOSC periods
}

void PicAdc::sleep( int mode )
{
    McuModule::sleep( mode );
    m_sleeping = m_sleeping && !m_adcClock; // Only sleep if running on system clock
    if( m_sleeping ) pauseEvents();
    else             resumeEvents();
}

//------------------------------------------------------
//-- PIC ADC Type 00 -----------------------------------

PicAdc00::PicAdc00( eMcu* mcu, QString name )
        : PicAdc( mcu, name )
{
}
PicAdc00::~PicAdc00(){}

void PicAdc00::setup()
{
    PicAdc::setup();

    m_ADSC = getRegBits("ADCS0,ADCS1", m_mcu );
    m_CHS  = getRegBits("CHS0,CHS1,CHS2", m_mcu );
    m_PCFG = getRegBits("PCFG0,PCFG1,PCFG2,PCFG3", m_mcu );
}

void PicAdc00::configureB( uint8_t newADCON1 ) // ADCON1
{
    m_leftAdjust = !getRegBitsBool( newADCON1, m_ADFM );

    uint8_t mode = getRegBitsVal( newADCON1, m_PCFG );
    if( mode != m_mode )
    {
        m_mode = mode;
        uint8_t analog = 0;

        switch( mode ) {
            case 0:  analog = 0b11111111; break;
            case 1:  analog = 0b11110111; break;
            case 2:  analog = 0b00011111; break;
            case 3:  analog = 0b00010111; break;
            case 4:  analog = 0b00001011; break;
            case 5:  analog = 0b00000011; break;
            case 8:  analog = 0b11110011; break;
            case 9:  analog = 0b00111111; break;
            case 10: analog = 0b00110111; break;
            case 11: analog = 0b00110011; break;
            case 12: analog = 0b00010011; break;
            case 13: analog = 0b00000011; break;
            case 14:
            case 15: analog = 0b00000001;
        }
        for( uint i=0; i<m_adcPin.size(); ++i)
            if( m_adcPin[i] ) m_adcPin[i]->setAnalog( analog & (1<<i) );
}   }

void PicAdc00::updtVref()
{
    m_vRefP = m_mcu->vdd();
    m_vRefN = 0;

    switch( m_mode ){
        case 1:
        case 3:
        case 5:
        case 10: m_vRefP = m_pRefPin->getVoltage(); break;
        case 8:
        case 11:
        case 12:
        case 13:
        case 15: m_vRefP = m_pRefPin->getVoltage();
                 m_vRefN = m_nRefPin->getVoltage();
}   }

//------------------------------------------------------
//-- PIC ADC Type 01 -----------------------------------

PicAdc01::PicAdc01( eMcu* mcu, QString name )
    : PicAdc( mcu, name )
{
}
PicAdc01::~PicAdc01(){}

void PicAdc01::setup()
{
    PicAdc::setup();

    m_leftAdjust = false; // 8 bits

    m_ADSC = getRegBits( "ADCS0,ADCS1", m_mcu );
    m_CHS  = getRegBits( "CHS0,CHS1,CHS2", m_mcu );
    m_PCFG = getRegBits( "PCFG0,PCFG1,PCFG2", m_mcu );
}

void PicAdc01::configureB( uint8_t newADCON1 ) // ADCON1
{
    uint8_t mode = getRegBitsVal( newADCON1, m_PCFG );
    if( mode != m_mode )
    {
        m_mode = mode;
        uint8_t analog = 0;

        switch( mode ) {
        case 0: analog = 0b11111; break;
        case 1: analog = 0b10111; break;
        case 2: analog = 0b11111; break;
        case 3: analog = 0b10111; break;
        case 4: analog = 0b01011; break;
        case 5: analog = 0b00011; break;
        case 6:
        case 7: analog = 0b00000;
        }
        for( uint i=0; i<m_adcPin.size(); ++i)
            if( m_adcPin[i] ) m_adcPin[i]->setAnalog( analog & (1<<i) );
    }   }

void PicAdc01::updtVref()
{
    m_vRefP = m_mcu->vdd();
    m_vRefN = 0;

    switch( m_mode ){
    case 1:
    case 3:
    case 5: m_vRefP = m_pRefPin->getVoltage(); break;
    }
}

//------------------------------------------------------
//-- PIC ADC Type 02 -----------------------------------

PicAdc02::PicAdc02( eMcu* mcu, QString name )
    : PicAdc( mcu, name )
{
}
PicAdc02::~PicAdc02(){}

void PicAdc02::setup()
{
    PicAdc::setup();

    m_leftAdjust = false; // 8 bits
    m_convTime = m_mcu->psInst()*12;

    m_CHS  = getRegBits( "CHS0,CHS1", m_mcu );
    m_ANS = getRegBits( "ANS0,ANS1", m_mcu );
}

void PicAdc02::configureA( uint8_t newADCON0 ) // ADCON0
{
    m_enabled    = getRegBitsBool(  newADCON0, m_ADON );
    m_channel    = getRegBitsVal(   newADCON0, m_CHS );

    int ansel = getRegBitsVal( newADCON0, m_ANS );
    m_adcPin[0]->setAnalog( ansel & 0b01 ? true : false );
    m_adcPin[1]->setAnalog( ansel & 0b10 ? true : false );

    bool convert = getRegBitsBool( newADCON0, m_GODO );
    if( !m_converting && convert ) startConversion();
}

void PicAdc02::startConversion()
{
    if( !m_enabled ) return;
    if( m_channel > 1 ) specialConv();
    else                McuAdc::startConversion();
}

void PicAdc02::specialConv()
{
    m_converting = true;
    updtVref();

    double volt = 0.6;

    m_adcValue = (double)m_maxValue*volt/(m_vRefP-m_vRefN);
    if( m_adcValue > m_maxValue ) m_adcValue = m_maxValue;

    Simulator::self()->addEvent( m_convTime, this );
}

//------------------------------------------------------
//-- PIC ADC Type 1 ------------------------------------

PicAdc1::PicAdc1( eMcu* mcu, QString name )
       : PicAdc( mcu, name )
{
}
PicAdc1::~PicAdc1(){}

void PicAdc1::setup()
{
    PicAdc::setup();

    m_ANSELH = nullptr;
    m_ANSEL  = m_mcu->getReg( "ANSEL" );
    watchRegNames( "ANSEL" , R_WRITE, this, &PicAdc1::setANSEL , m_mcu );
}

void PicAdc1::setANSEL( uint8_t newANSEL )
{
    *m_ANSEL = newANSEL;
    updtANSEL();
}

void PicAdc1::updtANSEL()
{
    uint16_t analog = *m_ANSEL;
    if( m_ANSELH ) analog |= (*m_ANSELH << 8);
    for( uint i=0; i<m_adcPin.size(); ++i)
        if( m_adcPin[i] ) m_adcPin[i]->setAnalog( (analog>>i) & 1 );
}

void PicAdc1::updtVref()
{
    m_vRefP = (m_mode & 1) ? m_pRefPin->getVoltage() : m_mcu->vdd();
    if( m_nRefPin ) m_vRefN = (m_mode & 0b00000010) ? m_nRefPin->getVoltage() : 0;
}

//------------------------------------------------------
//-- PIC ADC Type 10 p16F88x ---------------------------

PicAdc10::PicAdc10( eMcu* mcu, QString name )
        : PicAdc1( mcu, name )
{
}
PicAdc10::~PicAdc10(){}

void PicAdc10::setup()
{
    PicAdc1::setup();

    m_ADSC = getRegBits("ADCS0,ADCS1", m_mcu );
    m_CHS  = getRegBits("CHS0,CHS1,CHS2,CHS3", m_mcu );
    m_VCFG = getRegBits("VCFG0,VCFG1", m_mcu );

    m_ANSELH = m_mcu->getReg("ANSELH" );
    watchRegNames("ANSELH", R_WRITE, this, &PicAdc10::setANSELH, m_mcu );
}

void PicAdc10::configureB( uint8_t newADCON1 ) // ADCON1
{
    m_leftAdjust = !getRegBitsBool( newADCON1, m_ADFM );
    m_mode       =  getRegBitsVal(  newADCON1, m_VCFG );
}

void PicAdc10::setANSELH( uint8_t newANSELH )
{
    *m_ANSELH = newANSELH;
    updtANSEL();
}

//------------------------------------------------------
//-- PIC ADC Type 11 p12F675 ---------------------------

PicAdc11::PicAdc11( eMcu* mcu, QString name )
        : PicAdc1( mcu, name )
{
}
PicAdc11::~PicAdc11(){}

void PicAdc11::setup()
{
    PicAdc1::setup();

    m_ADSC = getRegBits("ADCS0,ADCS1,ADCS2", m_mcu );
    m_CHS  = getRegBits("CHS0,CHS1,CHS2", m_mcu );
    m_VCFG = getRegBits("VCFG", m_mcu );
}

void PicAdc11::configureA( uint8_t newADCON0 )
{
    m_leftAdjust = !getRegBitsBool( newADCON0, m_ADFM );
    m_mode       = getRegBitsVal(   newADCON0, m_VCFG );
    m_enabled    = getRegBitsBool(  newADCON0, m_ADON );
    m_channel    = getRegBitsVal(   newADCON0, m_CHS );

    bool convert = getRegBitsBool( newADCON0, m_GODO );
    if( !m_converting && convert ) startConversion();
}

void PicAdc11::setANSEL( uint8_t newANSEL )
{
    uint8_t prs = getRegBitsVal( newANSEL, m_ADSC );
    setAdcClock( prs );
    PicAdc1::setANSEL( newANSEL );
}

//------------------------------------------------------
//-- PIC ADC Type 20 p16f1826 --------------------------

PicAdc20::PicAdc20( eMcu* mcu, QString name )
        : PicAdc( mcu, name )
{
}
PicAdc20::~PicAdc20(){}

void PicAdc20::setup()
{
    PicAdc::setup();

    m_ADSC = getRegBits("ADCS0,ADCS1,ADCS2", m_mcu );
    m_CHS  = getRegBits("CHS0,CHS1,CHS2,CHS3,CHS4", m_mcu );
    m_ADXREF = getRegBits("ADPREF0,ADPREF1,ADNREF", m_mcu );

    m_fvr = (PicVrefE*)m_mcu->vrefModule();
}

void PicAdc20::configureA (uint8_t newADCON0 )
{
    m_enabled    = getRegBitsBool( newADCON0, m_ADON );
    m_channel    = getRegBitsVal(  newADCON0, m_CHS );
    bool convert = getRegBitsBool( newADCON0, m_GODO );
    if( !m_converting && convert ) startConversion();
}

void PicAdc20::configureB( uint8_t newADCON1 )
{
    m_leftAdjust = !getRegBitsBool( newADCON1, m_ADFM );

    m_mode = getRegBitsVal( newADCON1, m_ADXREF );

    uint8_t prs = getRegBitsVal( newADCON1, m_ADSC );
    setAdcClock( prs );
}

void PicAdc20::updtVref()
{
    m_vRefP = m_mcu->vdd();  // VREF+ is connected to VDD
    switch ( m_mode ) {
    case 2: m_vRefP = m_pRefPin->getVoltage(); break; // VREF+ is connected to external VREF+ pin
    case 3: m_vRefP = m_fvr->getAdcVref();     break; // VREF+ is connected to internal Fixed Voltage Reference (FVR) module
    }
    m_vRefN = (m_mode & 0b00000100) ? m_nRefPin->getVoltage() : 0;
}

//------------------------------------------------------
//-- PIC ADC Type 3 ------------------------------------

PicAdc3::PicAdc3( eMcu* mcu, QString name )
       : PicAdc( mcu, name )
{
}
PicAdc3::~PicAdc3(){}

//------------------------------------------------------
//-- PIC ADC Type 30 p18F4520 --------------------------

PicAdc18::PicAdc18( eMcu* mcu, QString name, bool pins28 )
        : PicAdc( mcu, name )
{
    m_pins28 = pins28;
    m_acquiring = false;
    m_adcs = 0;
    m_acqt = 0;
    m_vcfg = 0;
    m_mode = 0xFF; // force PCFG decode on first ADCON1 write
}

PicAdc18::~PicAdc18(){}

void PicAdc18::setup()
{
    PicAdc::setup();

    for( McuPin* pin : m_adcPin )
        if( pin ) static_cast<PicPin*>( pin )->setAnalogZero();

    m_ADSC = getRegBits("ADCS0,ADCS1,ADCS2", m_mcu ); // in ADCON2
    m_CHS  = getRegBits("CHS0,CHS1,CHS2,CHS3", m_mcu ); // in ADCON0
    m_PCFG = getRegBits("PCFG0,PCFG1,PCFG2,PCFG3", m_mcu ); // in ADCON1
    m_VCFG = getRegBits("VCFG0,VCFG1", m_mcu ); // in ADCON1
    m_ACQT = getRegBits("ACQT0,ACQT1,ACQT2", m_mcu ); // in ADCON2
}

void PicAdc18::initialize()
{
    PicAdc::initialize();
    m_acquiring = false;
}

void PicAdc18::startConversion()
{
    if( !m_enabled ) return;

    static const uint8_t acqTad[8] = { 0, 2, 4, 6, 8, 12, 16, 20 };

    m_adcClock = (m_adcs & 3) == 3; // ADCS = x11: own RC oscillator
    uint64_t tad = m_adcClock ? 4*1e6 : m_mcu->psInst()*m_prescList[m_adcs]/4;
    m_convTime   = 12*tad;

    if( m_acqt && !m_acquiring ) // Voltage is sampled at the end of acquisition time
    {
        m_converting = true;
        m_acquiring  = true;
        Simulator::self()->addEvent( acqTad[m_acqt]*tad, this );
        return;
    }
    m_acquiring = false;

    uint channel = m_channel;
    if( m_pins28 && channel > 4 ) m_channel = channel < 8 ? 0xFF : channel-3; // Position in list of pins
    PicAdc::startConversion();
    m_channel = channel;
}

void PicAdc18::runEvent()
{
    if( m_acquiring ) startConversion();
    else              PicAdc::runEvent();
}

void PicAdc18::configureA( uint8_t newADCON0 ) // ADCON0: ADON, GO/DONE, CHS
{
    m_enabled = getRegBitsBool( newADCON0, m_ADON );
    m_channel = getRegBitsVal(  newADCON0, m_CHS );

    bool convert = getRegBitsBool( newADCON0, m_GODO );
    if( m_converting && !(convert && m_enabled) ) // Conversion aborted
    {
        Simulator::self()->cancelEvents( this );
        m_converting = m_acquiring = false;
    }
    if( !m_converting && convert ) startConversion();
}

void PicAdc18::configureB( uint8_t newADCON1 ) // ADCON1: PCFG, VCFG
{
    m_vcfg = getRegBitsVal( newADCON1, m_VCFG );

    uint8_t mode = getRegBitsVal( newADCON1, m_PCFG );
    if( mode == m_mode ) return;
    m_mode = mode;

    // PCFG analog channels (4520, pin list is in AN0..AN12 order):
    // 0,1,2 = all analog; 3..14 = AN0..AN(15-mode) analog; 15 = none.
    uint16_t analog;
    if( mode <= 2 )       analog = 0x1FFF;
    else if( mode == 15 ) analog = 0;
    else                  analog = (1 << (15 - mode)) - 1;

    for( uint i=0; i<m_adcPin.size(); ++i )
    {
        uint channel = (m_pins28 && i > 4) ? i+3 : i;
        if( m_adcPin[i] ) m_adcPin[i]->setAnalog( (analog >> channel) & 1 );
    }
}

void PicAdc18::configureC( uint8_t newADCON2 ) // ADCON2: ADCS, ACQT, ADFM
{
    m_leftAdjust = !getRegBitsBool( newADCON2, m_ADFM );

    // ADCS2:0 -> FOSC/2, FOSC/8, FOSC/32, FRC, FOSC/4, FOSC/16, FOSC/64, FRC
    // (FRC is 011 and 111; the XML prescaler list holds 0 for those).
    m_adcs = getRegBitsVal( newADCON2, m_ADSC );
    m_acqt = getRegBitsVal( newADCON2, m_ACQT );
}

void PicAdc18::updtVref()
{
    m_vRefP = (m_vcfg & 1 && m_pRefPin) ? m_pRefPin->getVoltage() : m_mcu->vdd();
    m_vRefN = (m_vcfg & 2 && m_nRefPin) ? m_nRefPin->getVoltage() : 0;
}



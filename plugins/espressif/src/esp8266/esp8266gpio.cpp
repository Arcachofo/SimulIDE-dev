/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "esp8266gpio.h"
#include "esp8266iomux.h"

Esp8266Gpio::Esp8266Gpio( QemuDevice* mcu, QString name, uint64_t memStart, uint64_t memEnd )
           : QemuModule( mcu, name, 0, nullptr, memStart, memEnd )
           , eElement( name )
{
    m_dummyPin = new Esp8266Pin( 0, "dummy", mcu, nullptr );
    m_dummyPin->setVisible( false );

    for( int i=0; i<PinCount; ++i ) m_espPad[i] = nullptr;
}

Esp8266Gpio::~Esp8266Gpio() {}

void Esp8266Gpio::stamp()
{
    for( Esp8266Pin* pad : m_espPad )
        if( pad ) pad->changeCallBack( this );
}

void Esp8266Gpio::reset()
{
    m_gpioState = 0;
    m_gpioEnable = 0;
    m_rtcOut = 0;
    m_rtcEnable = 0;
    m_lastInput = 0;

    for( int i=0; i<PinCount; ++i )
    {
        Esp8266Pin* pad = m_espPad[i];
        if( !pad ) continue;
        pad->setPortState( false );
        pad->setPortDir( false );
        pad->setOpenDrain( false );
    }
}

void Esp8266Gpio::voltChanged()
{
    uint32_t value = readPort();
    if( value == m_lastInput ) return;
    //qDebug() << "Esp8266Gpio::voltChanged" << value;
    m_lastInput = value;

    m_arena->gpioIn = m_lastInput;
    m_arena->gpioSeq++;
}

Esp8266Pin* Esp8266Gpio::createPin( int number, QString id, QemuDevice* mcu )
{
    if( number < 0 || number >= PinCount ) return nullptr;

    Esp8266Pin* pin = new Esp8266Pin( number, id, mcu, m_dummyPin );
    pin->setOutHighV( 3.3 );
    pin->setInputHighV( 1.65 );
    pin->setInputLowV( 1.65 );
    m_espPad[number] = pin;
    return pin;
}

Esp8266Pin* Esp8266Gpio::pin( int number ) const
{
    if( number < 0 || number >= PinCount ) return nullptr;
    return m_espPad[number];
}

uint32_t Esp8266Gpio::readPort() const
{
    uint32_t value = 0;
    for( int i=0; i<PinCount; ++i )
        if( m_espPad[i] && m_espPad[i]->getInpState() ) value |= 1u << i;
    return value;
}

void Esp8266Gpio::setGpioState( uint32_t newState )
{
    if( m_gpioState == newState ) return;

    uint32_t changed = m_gpioState ^ newState;

    for( int i=0; i<GpioCount; ++i )
    {
        uint32_t mask = 1u << i;
        Esp8266Pin* pad = m_espPad[i];
        if( pad && (changed & mask) ) pad->setPortState( newState & mask );
    }

    m_gpioState = newState;
}

void Esp8266Gpio::setGpioDir( uint32_t newEnable )
{
    if( m_gpioEnable == newEnable ) return;

    uint32_t changed = m_gpioEnable ^ newEnable;

    for( int i=0; i<GpioCount; ++i )
    {
        uint32_t mask = 1u << i;
        Esp8266Pin* pad = m_espPad[i];
        if( pad && (changed & mask) ) pad->setPortDir( newEnable & mask );
    }

    m_gpioEnable = newEnable;
}

void Esp8266Gpio::applyRtcGpio()
{
    Esp8266Pin* pad = m_espPad[16];
    if( !pad ) return;

    if( m_rtcEnable & 1 )
    {
        pad->setPortDir( true );
        pad->setPortState( m_rtcOut & 1 );
    }
    else pad->setPortDir( false );
}

void Esp8266Gpio::readRegister()
{
    uint32_t value = 0;

    uint64_t address = m_eventAddress - m_memStart;

    if( address == 0x18 ) value = readPort();
    /// TODO: move to RTC module.
    //else if( m_eventAddress == RtcBridgeBase + 0x8c )
    //    value = (readPort() >> 16) & 1;
    //qDebug() << "Esp8266Gpio::readRegister" << address << value;
    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

void Esp8266Gpio::writeRegister()
{
    uint64_t address = m_eventAddress - m_memStart;

    uint64_t value = m_eventValue & 0x1ffff;

    if     ( address == 0x00 ) setGpioState( value );
    else if( address == 0x0c ) setGpioDir( value );
    else if( address >= PadCfgBase && address < PadCfgBase + 4*GpioCount )
    {
        // GPIO_PINn pad config: bit 2 is PAD_DRIVER (1 = open-drain)
        Esp8266Pin* pad = m_espPad[(address - PadCfgBase)/4];
        if( pad ) pad->setOpenDrain( value & PadDriverBit );
    }
    //else if( address == RtcBridgeBase + 0x68 )
    //{
    //    m_rtcOut = value & 1;
    //    applyRtcGpio();
    //}
    //else if( address == RtcBridgeBase + 0x74 )
    //{
    //    m_rtcEnable = value & 1;
    //    applyRtcGpio();
    //}
    //else qDebug() << "Esp8266Gpio::writeRegister not implemented:" << "0x"+QString::number( m_eventAddress, 16) << "0x"+QString::number( m_memEnd, 16);
}

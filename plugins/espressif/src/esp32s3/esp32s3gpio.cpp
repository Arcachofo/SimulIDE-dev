/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32s3gpio.h"

#define U0RXD m_matrixIn[12]
#define U0TXD m_matrixOut[12]

#define GPIO_OUT_REG                   0x004
#define GPIO_OUT_W1TS_REG              0x008
#define GPIO_OUT_W1TC_REG              0x00C
#define GPIO_OUT1_REG                  0x010
#define GPIO_OUT1_W1TS_REG             0x014
#define GPIO_OUT1_W1TC_REG             0x018
#define GPIO_ENABLE_REG                0x020
#define GPIO_ENABLE_W1TS_REG           0x024
#define GPIO_ENABLE_W1TC_REG           0x028
#define GPIO_ENABLE1_REG               0x02C
#define GPIO_ENABLE1_W1TS_REG          0x030
#define GPIO_ENABLE1_W1TC_REG          0x034
#define GPIO_IN_REG                    0x03C
#define GPIO_IN1_REG                   0x040
#define GPIO_PIN_REG_BASE              0x074
#define GPIO_FUNC_IN_SEL_CFG_BASE      0x154
#define GPIO_FUNC_OUT_SEL_CFG_BASE     0x554

#define ESP32S3_GPIO_PIN_COUNT         49
#define ESP32S3_GPIO_BANK1_MASK        0x0001FFFF

Esp32S3Gpio::Esp32S3Gpio( QemuDevice* mcu, QString name, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
           : Esp32Gpio( mcu, name, 0, clk, memStart, memEnd )
{
    m_pinCount = ESP32S3_GPIO_PIN_COUNT;
}

Esp32S3Gpio::~Esp32S3Gpio() {}

void Esp32S3Gpio::reset()
{
    Esp32Gpio::reset();
    m_gpioState1 = 0;
    m_gpioEnable1 = 0;
}

uint32_t Esp32S3Gpio::readGpioBank( int bank ) const
{
    uint32_t value = 0;
    int firstPin = bank ? 32 : 0;
    int lastPin = bank ? m_pinCount : 32;

    for( int pin=firstPin; pin<lastPin; ++pin )
    {
        Esp32Pin* espPin = m_espPad[pin];
        if( espPin && espPin->getInpState() ) value |= 1u << (pin-firstPin);
    }
    return value;
}

void Esp32S3Gpio::readRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    uint32_t value = 0;

    switch( offset )
    {
        case GPIO_OUT_REG:    value = m_gpioState;     break;
        case GPIO_OUT1_REG:   value = m_gpioState1;    break;
        case GPIO_ENABLE_REG: value = m_gpioEnable;    break;
        case GPIO_ENABLE1_REG:value = m_gpioEnable1;   break;
        case GPIO_IN_REG:     value = readGpioBank( 0 ); break;
        case GPIO_IN1_REG:    value = readGpioBank( 1 ); break;
        default: break;
    }

    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

void Esp32S3Gpio::setGpioState1( uint32_t newState )
{
    newState &= ESP32S3_GPIO_BANK1_MASK;
    if( m_gpioState1 == newState ) return;

    uint32_t changed = m_gpioState1 ^ newState;
    for( int pin=32; pin<m_pinCount; ++pin )
    {
        uint32_t mask = 1u << (pin-32);
        Esp32Pin* espPin = m_espPad[pin];
        if( espPin && (changed & mask) ) espPin->setOutState( newState & mask );
    }
    m_gpioState1 = newState;
}

void Esp32S3Gpio::setGpioDir1( uint32_t newEnable )
{
    newEnable &= ESP32S3_GPIO_BANK1_MASK;
    if( m_gpioEnable1 == newEnable ) return;

    uint32_t changed = m_gpioEnable1 ^ newEnable;
    for( int pin=32; pin<m_pinCount; ++pin )
    {
        uint32_t mask = 1u << (pin-32);
        Esp32Pin* espPin = m_espPad[pin];
        if( !espPin || !(changed & mask) ) continue;

        espPin->setPinMode( (newEnable & mask) ? output : input );
    }
    m_gpioEnable1 = newEnable;
}

void Esp32S3Gpio::matrixInChangedS3( int func )
{
    int pin = m_eventValue & 0x3F;
    if( pin >= m_pinCount || func < 0 || func >= 256 ) return;

    Esp32Pin* espPin = m_espPad[pin];
    if( !espPin ) return;

    funcPin fp = m_matrixIn[func];
    espPin->setMatrixFunc( m_eventValue, fp );
    espPin->selectMatrixFunc();
}

void Esp32S3Gpio::matrixOutChangedS3( int pin )
{
    if( pin < 0 || pin >= m_pinCount ) return;

    Esp32Pin* espPin = m_espPad[pin];
    if( !espPin ) return;

    int func = m_eventValue & 0xFF;
    funcPin fp = m_matrixOut[func];
    espPin->setMatrixFunc( m_eventValue, fp );
    espPin->selectMatrixFunc();
}

void Esp32S3Gpio::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    uint32_t value = m_eventValue;

    switch( offset )
    {
        case GPIO_OUT_REG:     setGpioState( value );              return;
        case GPIO_OUT_W1TS_REG: setGpioState( m_gpioState | value );  return;
        case GPIO_OUT_W1TC_REG: setGpioState( m_gpioState & ~value ); return;
        case GPIO_OUT1_REG:    setGpioState1( value );              return;
        case GPIO_OUT1_W1TS_REG:setGpioState1( m_gpioState1 | value ); return;
        case GPIO_OUT1_W1TC_REG:setGpioState1( m_gpioState1 & ~value );return;
        case GPIO_ENABLE_REG:  setGpioDir( value );                 return;
        case GPIO_ENABLE_W1TS_REG:setGpioDir( m_gpioEnable | value ); return;
        case GPIO_ENABLE_W1TC_REG:setGpioDir( m_gpioEnable & ~value );return;
        case GPIO_ENABLE1_REG: setGpioDir1( value );                return;
        case GPIO_ENABLE1_W1TS_REG:setGpioDir1( m_gpioEnable1 | value ); return;
        case GPIO_ENABLE1_W1TC_REG:setGpioDir1( m_gpioEnable1 & ~value );return;
        default: break;
    }

    if( offset >= GPIO_PIN_REG_BASE && offset < GPIO_FUNC_IN_SEL_CFG_BASE-8 )
    {
        int pin = (offset - GPIO_PIN_REG_BASE)/4;
        if( pin < m_pinCount && m_espPad[pin] ) m_espPad[pin]->writePinReg( value );
    }
    else if( offset >= GPIO_FUNC_IN_SEL_CFG_BASE && offset < GPIO_FUNC_OUT_SEL_CFG_BASE )
    {
        matrixInChangedS3( (offset - GPIO_FUNC_IN_SEL_CFG_BASE)/4 );
    }
    else if( offset >= GPIO_FUNC_OUT_SEL_CFG_BASE
          && offset < uint64_t( GPIO_FUNC_OUT_SEL_CFG_BASE ) + m_pinCount*4 )
    {
        matrixOutChangedS3( (offset - GPIO_FUNC_OUT_SEL_CFG_BASE)/4 );
    }
}

void Esp32S3Gpio::createIoMux()
{
    funcPin disconnected = { nullptr, nullptr, "---" };
    funcPin gpio = { nullptr, nullptr, "GPIO" };

    // ESP32-S3 peripheral GPIO-matrix routes use IOMUX function 1.
    for( int i=0; i<m_pinCount; ++i )
    {
        if( !m_espPad[i] ) continue;
        m_espPad[i]->setMatrixFuncIndex( 1 );
        m_espPad[i]->setIoMuxFuncs( { gpio, gpio, disconnected, disconnected, disconnected, disconnected } );
    }

    // UART0 is available on the reset-default IOMUX pads: GPIO43 = U0TXD,
    // GPIO44 = U0RXD. Function 1 remains the GPIO-matrix route.
    if( m_espPad[43] ) m_espPad[43]->setIoMuxFuncs( { U0TXD, gpio, gpio, disconnected, disconnected, disconnected } );
    if( m_espPad[44] ) m_espPad[44]->setIoMuxFuncs( { U0RXD, gpio, gpio, disconnected, disconnected, disconnected } );
}

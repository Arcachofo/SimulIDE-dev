/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "esp32c3gpio.h"
#include "esp32usart.h"

#define GPIO_OUT_REG               0x004
#define GPIO_OUT_W1TS_REG          0x008
#define GPIO_OUT_W1TC_REG          0x00C
#define GPIO_ENABLE_REG            0x020
#define GPIO_ENABLE_W1TS_REG       0x024
#define GPIO_ENABLE_W1TC_REG       0x028
#define GPIO_IN_REG                0x03C
#define GPIO_IN1_REG               0x040
#define GPIO_PIN_REG_BASE          0x074
#define GPIO_FUNC_IN_SEL_BASE      0x130
#define GPIO_FUNC_OUT_SEL_BASE     0x554

#define C3_PIN_COUNT 22

Esp32C3Gpio::Esp32C3Gpio( QemuDevice* mcu, QString name, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
           : Esp32Gpio( mcu, name, 0, clk, memStart, memEnd )
{
    m_pinCount = C3_PIN_COUNT;
}
Esp32C3Gpio::~Esp32C3Gpio() {}

//void Esp32C3Gpio::reset()
//{
//
//}


void Esp32C3Gpio::readRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    uint32_t value = 0;

    switch( offset )
    {
        case GPIO_OUT_REG:    value = m_gpioState;  break;
        case GPIO_ENABLE_REG: value = m_gpioEnable; break;
        case GPIO_IN_REG:     value = readPort();   break;
        case GPIO_IN1_REG:    value = 0;            break; // GPIOs 0-21 fit in GPIO_IN_REG
        default: break;
    }

    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

void Esp32C3Gpio::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    uint32_t val = m_eventValue;

    if     ( offset == GPIO_OUT_REG )    setGpioState( val & 0x3FFFFF );
    else if( offset == GPIO_ENABLE_REG ) setGpioDir( val & 0x3FFFFF );
    else if( offset >= GPIO_PIN_REG_BASE
          && offset  < GPIO_FUNC_IN_SEL_BASE )
    {
        int64_t pinNumber = (offset - GPIO_PIN_REG_BASE)/4;
        if( pinNumber >= m_pinCount ) return;
        Esp32Pin* pin = m_espPad[pinNumber];
        if( pin ) pin->writePinReg( val );
    }
    else if( offset >= GPIO_FUNC_IN_SEL_BASE
          && offset < GPIO_FUNC_OUT_SEL_BASE )
    {
        int func = (offset - GPIO_FUNC_IN_SEL_BASE)/4;
        if( func >= 256 ) return;

        matrixInChanged( func );
    }
    else if( offset >= GPIO_FUNC_OUT_SEL_BASE )
    {
        int pin = (offset - GPIO_FUNC_OUT_SEL_BASE)/4;
        if( pin >= m_pinCount ) return;

        matrixOutChanged( pin );
    }
}

uint32_t Esp32C3Gpio::readPort()
{
    uint32_t data = 0;

    for( uint8_t i=0; i<m_pinCount; ++i ){
        IoPin* pin =  m_espPad[i];
        if( pin && pin->getInpState() ) data |= (1 << i);
    }

    return data;
}

#define U0RXD m_matrixIn[6]   // UART0 RX signal (also IOMUX FUNC0 of GPIO20)
#define U0TXD m_matrixOut[6]  // UART0 TX signal (also IOMUX FUNC0 of GPIO21)

void Esp32C3Gpio::createIoMux()
{
    funcPin DUMMY = { nullptr, nullptr, "---" };
    funcPin GPIO  = { nullptr, nullptr, "GPIO" }; /// FIXME: pointer to this, same than any peripheral, Gpio shouldn't control pin if it is assigned to other

    // ESP32-C3 PIN_FUNC_GPIO is IOMUX function 1. GPIO-matrix routes for
    // I2C (and UART) use that function, so configure the shared pin model to
    // install per-pin matrix bindings at index 1. ESP32 retains index 2.
    for( int i=0; i<m_pinCount; ++i )
    {
        if( !m_espPad[i] ) continue;
        m_espPad[i]->setMatrixFuncIndex( 1 );
        m_espPad[i]->setIoMuxFuncs( { GPIO, GPIO, DUMMY, DUMMY, DUMMY, DUMMY } );
    }

    // Default IOMUX functions (reset MCU_SEL=0):
    // GPIO20 = U0RXD (FUNC_U0RXD_U0RXD), GPIO21 = U0TXD (FUNC_U0TXD_U0TXD).
    // Esp32Pin::stamp() selects FUNC 0, so UART0 console works at boot
    // without firmware configuring the GPIO matrix.
    if( m_espPad[20] ) m_espPad[20]->setIoMuxFuncs( { U0RXD, GPIO, GPIO, DUMMY, DUMMY, DUMMY } );
    if( m_espPad[21] ) m_espPad[21]->setIoMuxFuncs( { U0TXD, GPIO, GPIO, DUMMY, DUMMY, DUMMY } );
}

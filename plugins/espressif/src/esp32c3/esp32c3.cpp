/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QDir>

#include "esp32c3.h"
#include "esp32c3gpio.h"
#include "esp32c3iomux.h"
#include "esp32c3spi.h"
#include "esp32c3led.h"
#include "esp32c3adc.h"
#include "esp32twi.h"
#include "esp32usart.h"
#include "itemlibrary.h"
#include "circuit.h"
#include "utils.h"
#include "espressifassets.h"

#include "stringprop.h"

#define tr(str) simulideTr("Esp32C3",str)

#define IOMEM_SIZE 0x80000
#define GPIO_BASE  0x00004000
#define IOMUX_BASE 0x00009004

Esp32C3::Esp32C3( QString type, QString id, QString device )
       : QemuDevice( type, id )
{
    m_area = QRect( 0, 0, 11*8, 11*8 );
    m_color = QColor( 50, 50, 70 );

    m_cpuFreq = 80000000;   // Reset: SOC_CLK = PLL, CPUPERIOD_SEL = 80 MHz
    m_apbFreq =  80000000;

    m_ioMem.resize( IOMEM_SIZE, 0 );
    m_ioMemStart = GPIO_BASE;

    m_gpio = new Esp32C3Gpio( this, id+"-GPIO", &m_apbFreq, GPIO_BASE, GPIO_BASE+0xFFF );
    m_iomux = new Esp32C3IoMux( this, id+"-IOMUX", m_gpio,  IOMUX_BASE, IOMUX_BASE+21*4+3 );

    m_device = "ESP32-C3";
    setPackageFile( ":/espressif/ESP/esp32c3/esp32-c3.package" );
    Chip::setName( m_device );

    Esp32Pin* dummyP = m_gpio->m_dummyPin;

    m_spiN = 1;
    m_spis.resize( m_spiN );
    m_spi = new Esp32C3Spi( this, id+"-SPI2", 0, &m_apbFreq,
                            0x00024000, 0x00024FFF );
    m_spis[0] = m_spi;
    m_spi->setPins( dummyP, dummyP, dummyP, dummyP );

    m_usartN = 2;
    m_usarts.resize( m_usartN );
    m_usarts[0] = new Esp32Usart( this, id+"Usart1", 0, &m_apbFreq, 0x00000000, 0x00000FFF, 21 );
    m_usarts[1] = new Esp32Usart( this, id+"Usart2", 1, &m_apbFreq, 0x00010000, 0x00010FFF, 21 );
    //m_gpio->setUarts( static_cast<Esp32Usart*>(m_usarts[0]), static_cast<Esp32Usart*>(m_usarts[1]) );
    for( int i=0; i<m_usartN; ++i ) m_usarts[i]->setPins({ dummyP, dummyP});

    m_i2cN = 1; // ESP32-C3 has a single I2C controller at 0x60013000
    m_i2cs.resize( m_i2cN );
    m_i2cs[0] = new Esp32Twi( this, id+"-I2C0", 0, &m_apbFreq, 0x00013000, 0x00013FFF );
    for( int i=0; i<m_i2cN; ++i ) m_i2cs[i]->setPins( dummyP, dummyP );

    m_leds = new Esp32C3Led( this, id+"-LEDC", &m_apbFreq,
                             0x00019000, 0x000190FF );
    m_leds->setDummy( dummyP );

    // APB_SARADC at 0x60040000 (IO offset 0x40000). Must be created before the
    // dummy module below, which covers the whole IO window.
    m_adc = new Esp32C3Adc( this, id+"-SARADC", 0, &m_apbFreq, 0x00040000, 0x00040FFF );

    m_dummyModule = new QemuModule( this, "UnMapped", 0, nullptr, 0, IOMEM_SIZE-1 );

    createMatrix();
    m_gpio->createIoMux();
}

Esp32C3::~Esp32C3() {}

bool Esp32C3::createArgs()
{
    m_executable = espressifQemuPath( "qemu-system-riscv32" );
    if( m_executable.isEmpty() ) return false;

    m_arguments.clear();
    m_arguments << m_shMemKey;
    m_arguments << "qemu-system-riscv32";

    //m_arguments << "-d";
    //m_arguments << "in_asm";

    m_arguments << "-M";
    m_arguments << "esp32c3";

    m_arguments << "-L";
    m_arguments << espressifRomDir();

    /// Only complete flash images are accepted: bootloader at 0x0, app at 0x10000.
    static const QList<qint64> c3Sizes = { 2*1024*1024, 4*1024*1024, 8*1024*1024, 16*1024*1024 };
    if( !isFullFlashImage( m_firmPath, 0x0, c3Sizes ) )
    {
        qDebug() << "ESP32-C3: not a full flash image (.bin, 2/4/8/16 MB, bootloader at 0x0):" << m_firmPath;
        qDebug() << "Use the .merged.bin file from Arduino";
        return false;
    }

    m_arguments << "-drive";
    m_arguments << "file="+m_firmPath+",if=mtd,format=raw";

    m_arguments << "-nic";
    m_arguments << "user,model=esp32c3_wifi,id=u1,net=192.168.4.0/24";

    m_arguments << "-global";
    m_arguments << "driver=timer.esp32c3.timg,property=wdt_disable,value=true";

    m_arguments << "-icount";
    m_arguments << "shift=4,align=off,sleep=off";

    return true;
}

void Esp32C3::stamp()
{
    // SAR ADC1 channels 0..4 -> GPIO0..GPIO4
    std::vector<Esp32Pin*> adcPins;
    for( int gpio=0; gpio<=4; ++gpio ) adcPins.push_back( m_gpio->m_espPad[gpio] );
    m_adc->setPins( adcPins );

    QemuDevice::stamp();
}

Pin* Esp32C3::addPin( QString id, QString type, QString label, int n, int x, int y, int angle, int length, double space )
{
    IoPin* pin = nullptr;

    if( type.contains( "rst", Qt::CaseInsensitive ) )
    {
        pin = new IoPin( angle, QPoint(x, y), m_id+"-"+id, n-1, this, input );
        m_rstPin = pin;
        pin->setOutHighV( 3.3 );
        pin->setPullup( 1e5 );
        pin->setInputHighV( 0.65 );
        pin->setInputLowV( 0.65 );
    }
    else if( type.compare( "nc", Qt::CaseInsensitive ) == 0 )
    {
        pin = new IoPin( angle, QPoint(x, y), m_id+"-"+id, n-1, this, input );
    }
    else
    {
        n = id.right(2).toInt();
        pin = m_gpio->createPin( n, id, this );
    }

    pin->setPos( x, y );
    pin->setPinAngle( angle );
    pin->setLength( length );
    pin->setSpace( space );
    pin->setLabelText( label );
    pin->setFlag( QGraphicsItem::ItemStacksBehindParent, true );
    return pin;
}

void Esp32C3::updtFrequency()
{
    if( m_cpuFreq == m_arena->regData
     && m_apbFreq == m_arena->regAddr ) return;

    m_cpuFreq = m_arena->regData;
    m_apbFreq = m_arena->regAddr;

    for( QemuModule* module : m_modules ) module->freqChanged();

    qDebug() << "Esp32C3::updtFrequency CPU:"<< m_cpuFreq/1000000 <<"MHz,  APB:"<< m_apbFreq/1000000 << "MHz";
}

void Esp32C3::createMatrix()
{
    funcPin disconnected = { nullptr, nullptr, "---" };
    for( int i=0; i<256; ++i )
    {
        m_gpio->m_matrixIn[i]  = disconnected;
        m_gpio->m_matrixOut[i] = disconnected;
    }
    m_gpio->m_matrixIn[6]  = { m_usarts[0], m_usarts[0]->getRxPinPtr(), "Rx0" }; // U0RXD
    m_gpio->m_matrixOut[6] = { m_usarts[0], m_usarts[0]->getTxPinPtr(), "Tx0" }; // U0TXD
    m_gpio->m_matrixIn[9]  = { m_usarts[1], m_usarts[1]->getRxPinPtr(), "Rx1" }; // U1RXD
    m_gpio->m_matrixOut[9] = { m_usarts[1], m_usarts[1]->getTxPinPtr(), "Tx1" }; // U1TXD

    m_gpio->m_matrixIn[53]  = { m_i2cs[0], m_i2cs[0]->getSclPinPtr(), "Scl0" }; // I2CEXT0_SCL
    m_gpio->m_matrixIn[54]  = { m_i2cs[0], m_i2cs[0]->getSdaPinPtr(), "Sda0" }; // I2CEXT0_SDA
    m_gpio->m_matrixOut[53] = { m_i2cs[0], m_i2cs[0]->getSclPinPtr(), "Scl0" }; // I2CEXT0_SCL
    m_gpio->m_matrixOut[54] = { m_i2cs[0], m_i2cs[0]->getSdaPinPtr(), "Sda0" }; // I2CEXT0_SDA

    // GP-SPI2 (FSPI) GPIO-matrix signal indices on ESP32-C3.
    m_gpio->m_matrixIn[63]  = { m_spi, m_spi->getCkPinPtr(), "Clk" };
    m_gpio->m_matrixIn[64]  = { m_spi, m_spi->getMiPinPtr(), "SpiQ" };
    m_gpio->m_matrixIn[65]  = { m_spi, m_spi->getMoPinPtr(), "SpiD" };
    m_gpio->m_matrixIn[68]  = { m_spi, m_spi->getSsPinPtr(), "CS0" };
    m_gpio->m_matrixOut[63] = { m_spi, m_spi->getCkPinPtr(), "Clk" };
    m_gpio->m_matrixOut[64] = { m_spi, m_spi->getMiPinPtr(), "SpiQ" };
    m_gpio->m_matrixOut[65] = { m_spi, m_spi->getMoPinPtr(), "SpiD" };
    m_gpio->m_matrixOut[68] = { m_spi, m_spi->getSsPinPtr(), "CS0" };

    // ESP32-C3 LEDC low-speed channel outputs (GPIO-matrix signal indices 45-50).
    for( int channel=0; channel<6; ++channel )
        m_gpio->m_matrixOut[45+channel] = { m_leds, m_leds->getPinPtr( channel ),
                                           "L"+QString::number(channel) };

    //for( int func : { 6, 9 } )
    //{
    //    if( m_matrixIn[func].pinPointer  ) *m_matrixIn[func].pinPointer  = m_dummyPin;
    //    if( m_matrixOut[func].pinPointer ) *m_matrixOut[func].pinPointer = m_dummyPin;
    //    if( m_matrixIn[func].module      )  m_matrixIn[func].module->connected( false );
    //}
}

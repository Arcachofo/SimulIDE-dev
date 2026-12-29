/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QDir>

#include "esp32s3.h"
#include "esp32s3gpio.h"
#include "esp32s3iomux.h"
#include "esp32s3led.h"
#include "esp32s3spi.h"
#include "esp32s3adc.h"
#include "esp32twi.h"
#include "esp32usart.h"
#include "itemlibrary.h"
#include "utils.h"
#include "espressifassets.h"

#define tr(str) simulideTr("Esp32S3",str)

#define IOMEM_SIZE 0xD1000
#define GPIO_BASE  0x00044000
#define GPIO_END   0x00044FFF
#define IOMUX_BASE 0x00009000
#define IOMUX_END  0x000090C7

Esp32S3::Esp32S3( QString type, QString id, QString device )
       : QemuDevice( type, id )
{
    m_area = QRect( 0, 0, 13*8, 22*8 );
    m_color = QColor( 50, 50, 70 );

    m_cpuFreq = 80000000;   // Reset: SOC_CLK = PLL, CPUPERIOD_SEL = 80 MHz
    m_apbFreq = 80000000;

    m_ioMem.resize( IOMEM_SIZE, 0 );
    m_ioMemStart = GPIO_BASE;

    m_gpio = new Esp32S3Gpio( this, id+"-GPIO", &m_apbFreq, GPIO_BASE, GPIO_END );
    m_iomux = new Esp32S3IoMux( this, id+"-IOMUX", m_gpio, IOMUX_BASE, IOMUX_END );
    m_leds = new Esp32S3Led( this, id+"-LEDC", &m_apbFreq, 0x00019000, 0x000190FF );
    m_adc  = new EspS3Adc( this, id+"-SENS", 0, &m_apbFreq, 0x00008800, 0x000088FF );

    m_device = "ESP32-S3";
    setPackageFile( ":/espressif/ESP/esp32s3/esp32-s3.package" );
    Chip::setName( m_device );

    m_usartN = 3;
    m_usarts.resize( m_usartN );
    m_usarts[0] = new Esp32Usart( this, id+"-UART0", 0, &m_apbFreq, 0x00000000, 0x00000FFF );
    m_usarts[1] = new Esp32Usart( this, id+"-UART1", 1, &m_apbFreq, 0x00010000, 0x00010FFF );
    m_usarts[2] = new Esp32Usart( this, id+"-UART2", 2, &m_apbFreq, 0x0002E000, 0x0002EFFF );

    Esp32Pin* dummyPin = m_gpio->m_dummyPin;
    m_leds->setDummy( dummyPin );

    m_i2cN = 2;
    m_i2cs.resize( m_i2cN );
    m_i2cs[0] = new Esp32Twi( this, id+"-I2C0", 0, &m_apbFreq, 0x00013000, 0x00013FFF );
    m_i2cs[1] = new Esp32Twi( this, id+"-I2C1", 1, &m_apbFreq, 0x00027000, 0x00027FFF );
    for( QemuTwi* i2c : m_i2cs ) i2c->setPins( dummyPin, dummyPin );

    m_spiN = 2;
    m_spis.resize( m_spiN );
    m_spis[0] = new Esp32S3Spi( this, id+"-SPI2", 2, &m_apbFreq, 0x00024000, 0x00024FFF );
    m_spis[1] = new Esp32S3Spi( this, id+"-SPI3", 3, &m_apbFreq, 0x00025000, 0x00025FFF );
    for( QemuSpi* spi : m_spis )
        spi->setPins( dummyPin, dummyPin, dummyPin, dummyPin );

    for( QemuUsart* usart : m_usarts ) usart->setPins( { dummyPin, dummyPin } );

    m_dummyModule = new QemuModule( this, "UnMapped", 0, nullptr, 0, IOMEM_SIZE-1 );

    createMatrix();
    m_gpio->createIoMux();
}

Esp32S3::~Esp32S3() {}

bool Esp32S3::createArgs()
{
    m_executable = espressifQemuPath( "qemu-system-xtensa" );
    if( m_executable.isEmpty() ) return false;

    m_arguments.clear();
    m_arguments << m_shMemKey;
    m_arguments << "qemu-system-xtensa";
    m_arguments << "-M" << "esp32s3";
    m_arguments << "-L" << espressifRomDir();

    if( !m_firmPath.isEmpty() )
    {
        /// Only complete flash images are accepted: bootloader at 0x0, app at 0x10000.
        static const QList<qint64> s3Sizes = { 2*1024*1024, 4*1024*1024, 8*1024*1024, 16*1024*1024 };
        if( !isFullFlashImage( m_firmPath, 0x0, s3Sizes ) )
        {
            qDebug() << "ESP32-S3: not a full flash image (.bin, 2/4/8/16 MB, bootloader at 0x0):" << m_firmPath;
            qDebug() << "Use the .merged.bin file from Arduino";
            return false;
        }

        m_arguments << "-drive";
        m_arguments << "file="+m_firmPath+",if=mtd,format=raw";
    }

    m_arguments << "-nic";
    m_arguments << "user,model=esp32s3_wifi,id=u1,net=192.168.4.0/24";

    //if( !m_extraAP.isEmpty() ){
    //    m_arguments << "-wifi-ap";
    //    m_arguments << "ssid="+m_extraAP+",channel="+QString::number(m_extraCh);
    //}

    m_arguments << "-global";
    m_arguments << "driver=timer.esp32c3.timg,property=wdt_disable,value=true";
    m_arguments << "-icount";
    m_arguments << "shift=4,align=off,sleep=off";

    return true;
}

void Esp32S3::stamp()
{
    m_cpuFreq = 80000000;   // Reset: SOC_CLK = PLL, CPUPERIOD_SEL = 80 MHz
    m_apbFreq = 80000000;

    // SAR ADC1 channels 0..9 -> GPIO1..GPIO10
    std::vector<Esp32Pin*> adcPins;
    for( int gpio=1; gpio<=10; ++gpio ) adcPins.push_back( m_gpio->m_espPad[gpio] );
    m_adc->setPins( adcPins );

    QemuDevice::stamp();
}

Pin* Esp32S3::addPin( QString id, QString type, QString label,
                      int n, int x, int y, int angle, int length, double space )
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

void Esp32S3::updtFrequency()
{
    if( m_cpuFreq == m_arena->regData
     && m_apbFreq == m_arena->regAddr ) return;

    m_cpuFreq = m_arena->regData;
    m_apbFreq = m_arena->regAddr;

    for( QemuModule* module : m_modules ) module->freqChanged();

    qDebug() << "Esp32S3::updtFrequency CPU:"<< m_cpuFreq/1000000 <<"MHz,  APB:"<< m_apbFreq/1000000 << "MHz";
}

void Esp32S3::createMatrix()
{
    funcPin disconnected = { nullptr, nullptr, "---" };
    for( int i=0; i<256; ++i )
    {
        m_gpio->m_matrixIn[i] = disconnected;
        m_gpio->m_matrixOut[i] = disconnected;
    }

    // ESP32-S3 GPIO-matrix signal indices from gpio_sig_map.h.
    const int uartRxSignals[] = { 12, 15, 18 };
    const int uartTxSignals[] = { 12, 15, 18 };
    for( int i=0; i<m_usartN; ++i )
    {
        m_gpio->m_matrixIn[uartRxSignals[i]] =
                { m_usarts[i], m_usarts[i]->getRxPinPtr(), QString("Rx%1").arg(i) };
        m_gpio->m_matrixOut[uartTxSignals[i]] =
                { m_usarts[i], m_usarts[i]->getTxPinPtr(), QString("Tx%1").arg(i) };
    }

    // Master-mode matrix signals: clock/MOSI/CS are peripheral outputs and
    // MISO (Q) is a peripheral input. The S3 signal IDs come from gpio_sig_map.h.
    const int spiSignals[][4] = {
        { 101, 102, 103, 110 }, // SPI2: CLK_OUT, Q_IN, D_OUT, CS0_OUT
        {  66,  67,  68,  71 }  // SPI3: CLK_OUT, Q_IN, D_OUT, CS0_OUT
    };
    for( int i=0; i<m_spiN; ++i )
    {
        QemuSpi* spi = m_spis[i];
        int clk = spiSignals[i][0];
        int miso = spiSignals[i][1];
        int mosi = spiSignals[i][2];
        int cs = spiSignals[i][3];
        m_gpio->m_matrixIn[miso]  = { spi, spi->getMiPinPtr(), "MISO" };
        m_gpio->m_matrixOut[clk]  = { spi, spi->getCkPinPtr(), "Clk" };
        m_gpio->m_matrixOut[mosi] = { spi, spi->getMoPinPtr(), "MOSI" };
        m_gpio->m_matrixOut[cs]   = { spi, spi->getSsPinPtr(), "CS0" };
    }

    // ESP32-S3 I2C GPIO-matrix signals from gpio_sig_map.h.
    const int i2cSignals[][2] = {
        { 89, 90 }, // I2CEXT0_SCL/SDA
        { 91, 92 }  // I2CEXT1_SCL/SDA
    };
    for( int i=0; i<m_i2cN; ++i )
    {
        int scl = i2cSignals[i][0];
        int sda = i2cSignals[i][1];
        QemuTwi* twi = m_i2cs[i];
        m_gpio->m_matrixIn[scl]  = { twi, twi->getSclPinPtr(), QString("Scl%1").arg(i) };
        m_gpio->m_matrixIn[sda]  = { twi, twi->getSdaPinPtr(), QString("Sda%1").arg(i) };
        m_gpio->m_matrixOut[scl] = { twi, twi->getSclPinPtr(), QString("Scl%1").arg(i) };
        m_gpio->m_matrixOut[sda] = { twi, twi->getSdaPinPtr(), QString("Sda%1").arg(i) };
    }

    // ESP32-S3 LEDC low-speed output signals, from gpio_sig_map.h.
    for( int channel=0; channel<8; ++channel )
        m_gpio->m_matrixOut[73+channel] = { m_leds, m_leds->getPinPtr(channel),
                                           "L"+QString::number(channel) };
}

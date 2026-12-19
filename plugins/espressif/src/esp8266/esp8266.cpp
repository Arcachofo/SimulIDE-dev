/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "esp8266.h"
#include "esp8266gpio.h"
#include "esp8266iomux.h"
#include "esp8266spi.h"
#include "esp32/esp32usart.h"
#include "qemumodule.h"
#include "iopin.h"
#include "utils.h"
#include "espressifassets.h"
#include "circuitwidget.h"

#define tr(str) simulideTr("Esp8266",str)

#define IOMEM_SIZE 0x00001000

/// Asks for an ESP8266 ROM dump and installs it. Returns true if installed.
static bool loadEsp8266Rom( const QString& dir )
{
    QString fileName = QFileDialog::getOpenFileName( nullptr, tr("Load ESP8266 ROM"), dir,
                       tr("ROM dump (*.rom *.bin);;All files (*.*)") );
    if( fileName.isEmpty() ) return false; // User cancels loading

    QString message;
    bool ok = espressifInstallEsp8266Rom( fileName, &message );
    if( ok ) QMessageBox::information( nullptr, tr("Load ESP8266 ROM"), message );
    else     QMessageBox::warning(     nullptr, tr("Load ESP8266 ROM"), message );
    return ok;
}

/// Explains how to get the ESP8266 mask ROM, which is not bundled, and offers to load it.
static void showMissingRomDialog( const QString& dir )
{
    static bool open = false;   // Several ESP8266 in the circuit: show it once
    if( open ) return;
    open = true;

    QDialog dialog;
    dialog.setWindowTitle( tr("ESP8266 ROM not installed") );

    QLabel* text = new QLabel(
        tr("<p>The ESP8266 needs the chip's mask ROM (64 KB) to run firmware.<br>"
           "SimulIDE can not include it: it is Espressif's code and has no license that allows redistribution.</p>"
           "<p>Load an ESP8266 ROM dump (64 KB).</p>"
           "<p>The simulation has been stopped: start it again after loading the ROM.</p>"), &dialog );
    text->setTextFormat( Qt::RichText );
    text->setTextInteractionFlags( Qt::TextSelectableByMouse );
    text->setWordWrap( true );

    QDialogButtonBox* buttons = new QDialogButtonBox( QDialogButtonBox::Close, &dialog );
    QPushButton* loadButton = buttons->addButton( tr("Load ROM..."), QDialogButtonBox::AcceptRole );
    loadButton->setDefault( true );
    QObject::connect( buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept );
    QObject::connect( buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject );

    QVBoxLayout* layout = new QVBoxLayout( &dialog );
    layout->addWidget( text );
    layout->addWidget( buttons );

    if( dialog.exec() == QDialog::Accepted ) loadEsp8266Rom( dir );
    open = false;
}

/// Arduino core layout: .bin up to 16 MB with E9 at 0x0 (eboot) and at 0x1000 (app).
static bool isArduinoImage( const QString& path )
{
    if( !path.endsWith( ".bin", Qt::CaseInsensitive ) ) return false;
    QFile file( path );
    if( !file.open( QIODevice::ReadOnly ) ) return false;
    qint64 size = file.size();
    if( size <= 0x1001 || size > 16*1024*1024 ) return false;

    auto headerAt = [&]( qint64 offset ) -> bool {
        if( !file.seek( offset ) ) return false;
        char byte = 0;
        return file.read( &byte, 1 ) == 1 && static_cast<uint8_t>( byte ) == 0xE9;
    };
    return headerAt( 0 ) && headerAt( 0x1000 );
}
#define IOMEM_BASE 0x00000300
#define IOMEM_END  0x000008FF

Esp8266::Esp8266( QString type, QString id, QString device )
       : QemuDevice( type, id )
{
    m_area = QRect( 0, 0, 11*8, 15*8 );
    m_color = QColor( 50, 50, 70 );
    m_ioMem.resize( IOMEM_SIZE, 0 );
    m_ioMemStart = 0x300;

    // GPIO and RTC GPIO window only; IO_MUX (0x800..) is a separate module.
    m_gpio  = new Esp8266Gpio( this, id+"-GPIO", 0x300, 0x3FF ); // , 0x7FF ); TODO: implement RTC GPIO16
    m_iomux = new Esp8266IoMux( this, id+"-IOMUX", 0x800, 0x8FF );
    m_iomux->setGpio( m_gpio );

    m_device = "ESP8266";
    setPackageFile( ":/espressif/ESP/esp8266/esp8266.package" );
    Chip::setName( m_device );

    // UART0 (0x60000000) and UART1 (0x60000f00). Both use the ESP32 UART
    // register layout; the bridge window is the register offset within
    // 0x60000000..0x600FFFFF, as written by the QEMU UART model.
    // Interrupts: UART0 = 34, UART1 = 35 (irqBase + n).
    m_usartN = 2;
    m_usarts.resize( m_usartN );
    m_usarts[0] = new Esp32Usart( this, id+"-UART0", 0, &m_apbFreq, 0x00000000, 0x0000007F, 34 );
    m_usarts[1] = new Esp32Usart( this, id+"-UART1", 1, &m_apbFreq, 0x00000F00, 0x00000F7F, 34 );

    // UART pins are routed to the pads by IO_MUX (see createIoMux()).
    IoPin* dummyP = m_gpio->dummyPin();
    for( QemuUsart* uart : m_usarts ) uart->setPins( { dummyP, dummyP } );

    // HSPI (SPI1, 0x60000100). Bridge window 0x100..0x1FF, see esp8266spi.h.
    m_spiN = 1;
    m_spis.resize( m_spiN );
    m_spis[0] = new Esp8266Spi( this, id+"-HSPI", 1, &m_apbFreq, 0x100, 0x1FF, dummyP );
    m_spis[0]->setPins( dummyP, dummyP, dummyP, dummyP );

    createIoMux();

    m_dummyModule = new QemuModule( this, "UnMapped", 0, nullptr, 0, IOMEM_SIZE );
}

Esp8266::~Esp8266()
{
    if( !m_flashTmp.isEmpty() ) QFile::remove( m_flashTmp );
}

/// Arduino ESP8266 core layout: eboot (E9) at 0x0, application (E9) at 0x1000,
/// the rest of the flash erased. Copies the file padded with 0xFF to the
/// smallest accepted flash size that fits it into a temp file.
bool Esp8266::padArduinoImage( qint64 size )
{
    static const QList<qint64> sizes = { 2*1024*1024, 4*1024*1024, 8*1024*1024, 16*1024*1024 };
    qint64 flashSize = 0;
    for( qint64 s : sizes ) if( s >= size ) { flashSize = s; break; }
    if( flashSize == 0 )
    {
        qDebug() << "ESP8266: image too large for a flash:" << size << m_firmPath;
        return false;
    }

    QFile firmware( m_firmPath );
    if( !firmware.open( QIODevice::ReadOnly ) ) return false;
    QByteArray data = firmware.readAll();
    firmware.close();

    if( !m_flashTmp.isEmpty() ) QFile::remove( m_flashTmp );
    QTemporaryFile tmp( QDir::tempPath()+"/simulide-esp8266-XXXXXX.bin" );
    tmp.setAutoRemove( false );
    if( !tmp.open() ) return false;
    m_flashTmp = tmp.fileName();

    tmp.write( data );
    tmp.write( QByteArray( int( flashSize - size ), char( 0xFF ) ) );
    tmp.close();
    return true;
}

void Esp8266::initialize()
{
    QemuDevice::initialize();
}

void Esp8266::stamp()
{
    m_cpuFreq = 0;
    m_apbFreq = 0;
    //m_usarts[0]->enable( true );
    QemuDevice::stamp();
}

bool Esp8266::createArgs()
{
    m_executable = espressifQemuPath( "qemu-system-xtensa" );
    if( m_executable.isEmpty() ) return false;

    QString firmPath = m_firmPath;
    if( firmPath.startsWith(":/") ) // Firmware embedded in the plugin: QEMU needs a real file
    {
        firmPath = espressifResourceFile( m_firmPath );
        if( firmPath.isEmpty() )
        {
            qDebug() << "ESP8266: embedded firmware not found:" << m_firmPath;
            return false;
        }
    }
    if( firmPath.isEmpty() || !QFileInfo::exists( firmPath ) )
    {
        qDebug() << "ESP8266: firmware file does not exist:" << firmPath;
        return false;
    }

    m_arguments.clear();
    m_arguments << m_shMemKey;
    m_arguments << "qemu-system-xtensa";
    m_arguments << "-M" << "esp8266-simul";

    m_arguments << "-L";
    m_arguments << espressifRomDir();

    /// The ESP8266 mask ROM is not bundled: the user installs a dump of their own chip's ROM.
    if( !espressifHasEsp8266Rom() )
    {
        qDebug() << "ESP8266: mask ROM not installed";
        // Stop the simulation and show the dialog once the start has completed, not in the middle of it
        QString dir = m_lastFirmDir;
        QTimer::singleShot( 0, [dir](){
            CircuitWidget::self()->powerCircOff();
            showMissingRomDialog( dir );
        } );
        return false;
    }
    m_arguments << "-L";
    m_arguments << espressifUserRomDir();

    /// Two accepted layouts:
    ///  - complete flash image (ESP-AT): E9 at 0x0 and at 0x10000, size 2/4/8/16 MB.
    ///  - Arduino core image: E9 at 0x0 (eboot) and at 0x1000 (app), padded
    ///    with 0xFF to the smallest accepted size.
    /// The flash is read once by QEMU; writes are not saved back to the file.
    static const QList<qint64> esp8266Sizes = { 2*1024*1024, 4*1024*1024, 8*1024*1024, 16*1024*1024 };
    QString flashPath = firmPath;
    if( isFullFlashImage( firmPath, 0x0, esp8266Sizes ) )
    {
        // used as is
    }
    else if( isArduinoImage( firmPath ) )
    {
        if( !padArduinoImage( QFileInfo( firmPath ).size() ) ) return false;
        flashPath = m_flashTmp;
    }
    else
    {
        qDebug() << "ESP8266: not a flash image (.bin with E9 at 0x0 and 0x10000, or 0x0 and 0x1000):" << firmPath;
        return false;
    }

    m_arguments << "-drive";
    m_arguments << "file="+flashPath+",if=mtd,format=raw,readonly=on";
    m_arguments << "-icount" << "shift=4,align=off,sleep=off";

    m_arguments << "-nic";
    m_arguments << "user,model=esp8266_wifi,id=u1,net=192.168.4.0/24";

    //m_arguments << "-d";
    //m_arguments << "guest_errors,unimp";//,esp-irq,esp-wifi,esp-xtensa";
    ////////m_arguments << "-dfilter";
    ////////m_arguments << "0x40201020+0x80,0x40201228+0x100,0x40105d44+0x20,0x40000e24+0x200";
    //m_arguments << "-D";
    //m_arguments << "/tmp/x.log";

    if( !m_extraArgs.isEmpty() )
        m_arguments << m_extraArgs.split( ' ', Qt::SkipEmptyParts );
    return true;
}

void Esp8266::updtFrequency()
{
    if( m_cpuFreq == m_arena->regData
     && m_apbFreq == m_arena->regAddr ) return;

    m_cpuFreq = m_arena->regData;
    m_apbFreq = m_arena->regAddr;

    for( QemuModule* module : m_modules ) module->freqChanged();

    //qDebug() << "Esp8266::updtFrequency CPU:"<< m_cpuFreq/1000000 <<"MHz,  APB:"<< m_apbFreq/1000000 << "MHz";
}

Pin* Esp8266::addPin( QString id, QString type, QString label,
                      int n, int x, int y, int angle, int length,
                      double space )
{
    IoPin* pin = nullptr;
    if( type.contains( "rst", Qt::CaseInsensitive ) )
    {
        pin = new IoPin( angle, QPoint(x,y), m_id+"-"+id, n-1, this, input );
        m_rstPin = pin;
        pin->setOutHighV( 3.3 );
        pin->setPullup( 1e5 );
        pin->setInputHighV( 0.65 );
        pin->setInputLowV( 0.65 );
    }
    else if( type.compare( "nc", Qt::CaseInsensitive ) == 0 )
        pin = new IoPin( angle, QPoint(x,y), m_id+"-"+id, n-1, this, input );
    else
    {
        int n = id.right(2).toInt();
        pin = m_gpio->createPin( n, id, this );
    }

    if( !pin ) return nullptr;

    pin->setPos( x, y );
    pin->setPinAngle( angle );
    pin->setLength( length );
    pin->setSpace( space );
    pin->setLabelText( label );
    pin->setFlag( QGraphicsItem::ItemStacksBehindParent, true );
    return pin;
}

// IO_MUX function table per pad. Index is the PERIPHS_IO_MUX_FUNC value.
// Source: ESP8266 RTOS SDK pin_mux_register.h (FUNC_* defines).
// UART0 and UART1 TX/RX and HSPI pads are wired to a peripheral; other
// functions are labels.
void Esp8266::createIoMux()
{
    funcPin DUMMY = { nullptr, nullptr, "---" };
    funcPin GPIO  = { nullptr, nullptr, "GPIO" };
    auto label = []( QString l ) { return funcPin{ nullptr, nullptr, l }; };

    funcPin U0TXD = { m_usarts[0], m_usarts[0]->getTxPinPtr(), "Tx0" };
    funcPin U0RXD = { m_usarts[0], m_usarts[0]->getRxPinPtr(), "Rx0" };

    // UART1 (Serial1): TX on GPIO2 (function 2) or GPIO7 (function 4),
    // RX on GPIO8 (function 4). Source: ESP8266 NONOS SDK eagle_soc.h
    // (FUNC_U1TXD=4, FUNC_U1RXD=4, FUNC_U1TXD_BK=2) and esp8266js iomux.ts.
    funcPin U1TXD = { m_usarts[1], m_usarts[1]->getTxPinPtr(), "Tx1" };
    funcPin U1RXD = { m_usarts[1], m_usarts[1]->getRxPinPtr(), "Rx1" };

    // HSPI pads, IO_MUX function 2 (GPIO12..15). MISO=Q, MOSI=D, CLK=Ck, CS=Cs.
    QemuSpi* hspi = m_spis[0];
    funcPin HSPIQ  = { hspi, hspi->getMiPinPtr(), "HSPIQ"  };
    funcPin HSPID  = { hspi, hspi->getMoPinPtr(), "HSPID"  };
    funcPin HSPICk = { hspi, hspi->getCkPinPtr(), "HSPICk" };
    funcPin HSPICs = { hspi, hspi->getSsPinPtr(), "HSPICs" };

    m_gpio->pin( 0)->setIoMuxFuncs( { GPIO          , label("SPICS2")   , DUMMY         , DUMMY, label("CLK_OUT") } );
    m_gpio->pin( 1)->setIoMuxFuncs( { U0TXD         , label("SPICS1")   , DUMMY         , GPIO , label("CLK_RTC_BK") } );
    m_gpio->pin( 2)->setIoMuxFuncs( { GPIO          , label("I2SO_WS")  , U1TXD         , DUMMY, label("Tx0_BK") } );
    m_gpio->pin( 3)->setIoMuxFuncs( { U0RXD         , label("I2SO_DATA"), DUMMY, GPIO   , label("CLK_XTAL_BK") } );
    m_gpio->pin( 4)->setIoMuxFuncs( { GPIO          , label("CLK_XTAL")       } ); // GPIO4
    m_gpio->pin( 5)->setIoMuxFuncs( { GPIO          , label("CLK_RTC")        } ); // GPIO5
    m_gpio->pin( 6)->setIoMuxFuncs( { label("SDCLK"), label("SPICLK")   , DUMMY         , GPIO } ); // GPIO6-11: flash SPI/SD pads.
    m_gpio->pin( 7)->setIoMuxFuncs( { label("SDd0") , label("SPIQ")     , DUMMY         , GPIO, U1TXD } );
    m_gpio->pin( 8)->setIoMuxFuncs( { label("SDd1") , label("SPID")     , DUMMY         , GPIO, U1RXD } );
    m_gpio->pin( 9)->setIoMuxFuncs( { label("SDd2") , label("SPIHD")    , DUMMY         , GPIO } );
    m_gpio->pin(10)->setIoMuxFuncs( { label("SDd3") , label("SPIWP")    , DUMMY         , GPIO, label("HSPIWP") } );
    m_gpio->pin(11)->setIoMuxFuncs( { label("SDCMD"), label("SPICS0")   , DUMMY         , GPIO } );
    m_gpio->pin(12)->setIoMuxFuncs( { label("MTDI") , label("I2SI_DATA"), HSPIQ , GPIO, label("DTR0") } ); // GPIO12-15: JTAG is function 0, HSPI is function 2, GPIO is function 3.
    m_gpio->pin(13)->setIoMuxFuncs( { label("MTCK") , label("I2SI_BCK") , HSPID, GPIO, label("CTS0") } );
    m_gpio->pin(14)->setIoMuxFuncs( { label("MTMS") , label("I2SI_WS")  , HSPICk, GPIO, label("DSR0") } );
    m_gpio->pin(15)->setIoMuxFuncs( { label("MTDO") , label("I2SO_BCK") , HSPICs, GPIO, label("RTS0") } );

    // GPIO16 has no IO_MUX: it is controlled by the RTC GPIO registers.
}

void Esp8266::contextMenu( QGraphicsSceneContextMenuEvent* event, QMenu* menu )
{
    QString label = espressifHasEsp8266Rom() ? tr("Replace ESP8266 ROM...") : tr("Load ESP8266 ROM...");
    QAction* romAction = menu->addAction( m_theme->icon(":/load.svg"), label );
    QObject::connect( romAction, &QAction::triggered, [=](){ slotLoadRom(); } );
    menu->addSeparator();

    QemuDevice::contextMenu( event, menu );
}

void Esp8266::slotLoadRom()
{
    loadEsp8266Rom( m_lastFirmDir );
}

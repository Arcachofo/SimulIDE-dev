/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <qtconcurrentrun.h>
#include <QElapsedTimer>
#include <QThread>
#include <QLibrary>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QDir>

#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/mman.h>
#include <sys/shm.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

#include "qemudevice.h"
#include "itemlibrary.h"
#include "qemuusart.h"
#include "qemuspi.h"
#include "qemutimer.h"
#include "qemutwi.h"
#include "circuitwidget.h"
#include "iopin.h"

#include "circuit.h"
#include "simulator.h"
#include "componentlist.h"
#include "utils.h"

#include "stringprop.h"

#define tr(str) simulideTr("QemuDevice",str)

QemuDevice* QemuDevice::m_pSelf = nullptr;
QHash<QString, createDevicePtr> QemuDevice::m_devices;

void QemuDevice::registerDevice( QString prefix, createDevicePtr factory )
{
    m_devices.insert( prefix, factory );
}

Component* QemuDevice::construct( QString type, QString id )
{
    QString device = Chip::getDevice( id );

    // Families provided by plugins (e.g. STM32, Esp32). Not loaded means nullptr.
    // The longest matching prefix wins, so "Esp32C3" is not taken by "Esp32".
    createDevicePtr factory = nullptr;
    int bestLen = 0;
    for( auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it )
    {
        if( device.startsWith( it.key() ) && it.key().length() > bestLen )
        {
            bestLen = it.key().length();
            factory = it.value();
        }
    }
    return factory ? factory( type, id, device ) : nullptr;
}

LibraryItem* QemuDevice::libraryItem()
{
    return new LibraryItem(
        "QemuDevice",
        "",
        "ic2.png",
        "QemuDevice",
        QemuDevice::construct );
}

QemuDevice::QemuDevice( QString type, QString id )
          : Chip( type, id )
{
    m_pSelf = this;
    m_rstPin = nullptr;
    m_restart   = 0;
    m_startTime = 0;

    m_firmware = "";

    uint64_t pid = QCoreApplication::applicationPid();
    m_shMemKey = QString::number( pid )+id;
    void* arena = nullptr;

    const int shMemSize = sizeof( qemuArena_t );

    // create the shared memory object
#ifdef __linux__
    const char* charMemKey = m_shMemKey.toLocal8Bit().data();
    m_shMemId = shm_open( charMemKey, O_CREAT | O_RDWR, 0666);
    if( m_shMemId != -1 )
    {
        ftruncate( m_shMemId, shMemSize );
        arena = mmap( 0, shMemSize, PROT_WRITE, MAP_SHARED, m_shMemId, 0 );
    }
#elif defined(_WIN32)
    const wchar_t* charMemKey = m_shMemKey.toStdWString().c_str();
    // Create a file mapping object
    HANDLE hMapFile = CreateFileMapping(
        INVALID_HANDLE_VALUE, // Use paging file
        NULL,                 // Default security
        PAGE_READWRITE,       // Read/write access
        0,                    // Maximum object size (high-order DWORD)
        shMemSize,            // Maximum object size (low-order DWORD)
        charMemKey );         // Name of the mapping object

    if( hMapFile != NULL )
        arena = MapViewOfFile( hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, shMemSize );

    m_wHandle = hMapFile;
#endif
    if( arena )
    {
        m_arena = (qemuArena_t*)arena;
        qDebug() << "QemuDevice::QemuDevice Shared Mem created" << shMemSize << "bytes";
    }else{
        m_arena = nullptr;
        m_shMemId = -1;
        qDebug() << "QemuDevice::QemuDevice Error creating arena";
    }

    m_qemuProcess.setProcessChannelMode( /*QProcess::MergedChannels*/ QProcess::ForwardedChannels ); // Merge stdout and stderr

    //Simulator::self()->addToUpdateList( this );

    addPropGroup( { tr("Main"),{
        new StrProp<QemuDevice>("Program", tr("Firmware"),""
                               , this, &QemuDevice::firmware, &QemuDevice::setFirmware ),

        new StrProp<QemuDevice>("Args", tr("Extra arguments"),""
                               , this, &QemuDevice::extraArgs, &QemuDevice::setExtraArgs )
    }, 0 } );
}
QemuDevice::~QemuDevice()
{
    //initialize();
#ifdef __linux__
    if( m_shMemId != -1 ) shm_unlink( m_shMemKey.toLocal8Bit().data() );
#elif defined(_WIN32)
    if( m_wHandle != NULL )
    {
        UnmapViewOfFile( (LPVOID)m_arena );
        CloseHandle( (HANDLE)m_wHandle );
    }
#endif

    for( QemuTwi*   twi : m_i2cs   ) delete twi;
    for( QemuSpi*   spi : m_spis   ) delete spi;
    for( QemuUsart* uar : m_usarts ) delete uar;
    for( QemuTimer* tim : m_timers ) delete tim;

    m_pSelf = nullptr;
}

void QemuDevice::initialize()
{
    if( m_shMemId == -1 ) return;

    m_arena->running = 0;

    m_qemuProcess.waitForFinished( 500 );
    if( m_qemuProcess.state() != QProcess::NotRunning )
    {
        m_qemuProcess.kill();
        qDebug() << "QemuDevice: Qemu proccess killed";
    }
    else qDebug() << "QemuDevice: Qemu proccess finished";
    //updateStep();

    m_qemuLaunched = false;
    m_crashed = false;
    m_restart = 0;
    for( QemuModule* module : m_modules )
    {
        //qDebug() << "QemuDevice::initialize" << module->name();
        module->reset();
    }
}

void QemuDevice::stamp()
{
    if( m_shMemId == -1 ) return;

    m_qemuLaunched = false;
    m_crashed = false;
    m_restart = 0;
    m_startTime = Simulator::self()->circTime();
    m_eventModule = nullptr;

    //m_lastTime = 0;
    m_arena->simuTime = 0;
    m_arena->qemuTime = 0;
    m_arena->regData = 0;
    m_arena->regAddr = 0;
    m_arena->irqNumber = 0;
    m_arena->irqLevel  = 0;
    m_arena->simuAction = 0;
    m_arena->qemuAction = 0;
    m_arena->loop_timeout_ns = 0;
    m_arena->running = 0;
    m_arena->ps_per_inst = 0;
    for( int i=0; i<2; ++i )
    {
        m_arena->i2cRxData[i] = 0;
        m_arena->i2cRxReady[i] = 0;
    }
    m_arena->gpioIn  = 0;
    m_arena->gpioSeq = 0;

    if( m_rstPin ) m_rstPin->changeCallBack( this );

    Simulator::self()->addEvent( 1, this ); // wait 1ps to read strap pins or whatever
    runQemu();
}

void QemuDevice::qemuFailed( QString error ) // The rest of the circuit keeps running
{
    qDebug() << "\nError:" << idLabel().toUtf8().data() << error.toUtf8().data() << "\n";
    m_qemuLaunched = false;
    m_crashed = true;
    update();
}

void QemuDevice::runQemu()
{
    if( !m_firmPath.isEmpty() && !QFileInfo::exists( m_firmPath ) )
    {
        qemuFailed( tr("Firmware file doesn't exist:")+"\n"+m_firmPath );
        return;
    }
    if( !createArgs() )
    {
        qemuFailed( m_firmPath.isEmpty() ? tr("No firmware loaded") : tr("Not started, see message above") );
        return;
    }

    QString executable = m_executable;
#ifdef _WIN32
    executable += ".exe";
#endif
    if( !QFileInfo::exists( executable ) )
    {
        qDebug() << "Error: QemuDevice::runQemu executable does not exist:" << Qt::endl << executable;
        qemuFailed( tr("Qemu can't start") );
        return;
    }
    m_qemuProcess.start( executable, m_arguments );

    constexpr qint64 waitTimeoutMs = 5000;
    QElapsedTimer timer;
    timer.start();
    qint64 nextCheck = 0;

    while( !m_arena->running )   // Wait for Qemu running
    {
        if( m_arena->simuTime )  // Qemu writes simuTime last: simuAction can be set but not ready yet
        {
            if     ( m_arena->simuAction == SIM_FREQ  ) updtFrequency();
            else if( m_arena->simuAction != SIM_EVENT ) doAction();

            m_arena->simuAction = 0;
            m_arena->simuTime   = 0;

            runModuleEvent();
        }

        qint64 elapsed = timer.elapsed();
        if( elapsed >= nextCheck )   // The state is only updated here: event loop is not running
        {
            nextCheck = elapsed+20;
            m_qemuProcess.waitForFinished( 0 );
        }
        bool timedOut = elapsed >= waitTimeoutMs;
        bool exited   = m_qemuProcess.state() == QProcess::NotRunning;

        if( timedOut || exited ) // Don't wait forever, and stop if Qemu already exited
        {
            qDebug() << ( timedOut ? "Error: QemuDevice::runQemu timeout"
                                   : "Error: QemuDevice::runQemu Qemu exited before running" );

            m_qemuProcess.waitForFinished( 500 );

            if( m_qemuProcess.exitStatus() != QProcess::NormalExit )
            {
                QString output = m_qemuProcess.readAllStandardError();
                if( !output.isEmpty() )
                {
                    QStringList lines = output.split("\n");
                    for( QString line : lines ) qDebug() << line.remove("\"");
                }
                qDebug() << m_qemuProcess.exitStatus();
                qDebug() << m_qemuProcess.error();
                qDebug() << m_qemuProcess.exitCode();
                qDebug() << m_qemuProcess.state();
            }
            //                    m_qemuProcess.kill();
            qemuFailed( tr("Qemu can't start") );
            return;
        }
    }
    m_qemuLaunched = true;
    qDebug() << "\nQemuDevice::runQemu started";

    //Simulator::self()->addEvent( 1, this );
}

//void QemuDevice::updateStep()
//{
//    return;
//
//    QString output = m_qemuProcess.readAllStandardOutput();
//    if( !output.isEmpty() )
//    {
//        QStringList lines = output.split("\n");
//        for( QString line : lines ) qDebug() << line.remove("\"");
//    }
//}

void QemuDevice::voltChanged()
{
    if( m_shMemId == -1 ) return;

    bool reset = !m_rstPin->getInpState();

    if( reset )
    {
        m_crashed = false;
        m_restart = 0;
        m_qemuLaunched = false;
        m_eventModule  = nullptr;
        m_arena->running = 0;
        Simulator::self()->cancelEvents( this );

        for( QemuModule* module : m_modules )
        {
            eElement* element = dynamic_cast<eElement*>( module );
            if( element ) Simulator::self()->cancelEvents( element );
            module->reset();
        }
        for( QemuUsart* usart : m_usarts ) usart->enable( false );

        for( Pin* pin : m_pin ) // Pins are inputs during reset
        {
            IoPin* ioPin = dynamic_cast<IoPin*>( pin );
            if( ioPin && ioPin != m_rstPin ) ioPin->setPinMode( input );
        }
        QMetaObject::invokeMethod( &m_qemuProcess, [=](){ stopQemu(); }, Qt::QueuedConnection );
    }
    else if( !m_crashed && !m_qemuLaunched && !m_restart ) // If it failed, try again after a reset
    {
        m_restart = 1;
        Simulator::self()->cancelEvents( this );
        Simulator::self()->addEvent( 1, this );  // Circuit time stops in runEvent() until Qemu is started
        QMetaObject::invokeMethod( &m_qemuProcess, [=](){ restart(); }, Qt::QueuedConnection );
    }
}

void QemuDevice::stopQemu() // GUI thread: QProcess can't be used in simulation thread
{
    if( m_qemuLaunched || m_qemuProcess.state() == QProcess::NotRunning ) return;
    m_qemuProcess.kill();
    m_qemuProcess.waitForFinished( 500 );
}

void QemuDevice::restart() // GUI thread
{
    Simulator::self()->waitThread();
    if( !m_restart ) return; // Simulation stopped or reset again

    stopQemu();
    Simulator::self()->cancelEvents( this );

    for( Pin* pin : m_pin ) // Pins to default state, like at simulation start
    {
        IoPin* ioPin = dynamic_cast<IoPin*>( pin );
        if( ioPin && ioPin != m_rstPin ) ioPin->stamp();
    }
    stamp();
}

void QemuDevice::runModuleEvent()
{
    if( m_eventModule )
    {
        m_eventModule->runAction();
        m_eventModule->m_eventAction = 0;
        m_eventModule = nullptr;
    }
}

void QemuDevice::runEvent()
{
    //if( !m_qemuLaunched ){
    //    runQemu();
    //    //return;
    //}
    if( m_restart ) // Wait for restart() in GUI thread
    {
        while( Simulator::self()->simState() >= SIM_RUNNING ) QThread::usleep( 100 );
        Simulator::self()->addEvent( 1, this );
        return;
    }
    if( !m_qemuLaunched ) return; // Qemu didn't start: nothing to wait for

    if( !m_arena->simuTime && m_qemuProcess.state() == QProcess::NotRunning ) // Don't wait forever
    {
        qemuFailed( tr("Qemu stopped: the firmware can be wrong") );
        return;
    }
    uint64_t now = Simulator::self()->circTime();
    //qDebug() << "   QemuDevice::runEvent"<< now;

    runModuleEvent();

    uint64_t nextTime = 0;
    while( true )
    {
        //m_arena->simuTime = 0;
        while( !m_arena->simuTime )   // Wait for next event from Qemu
        {
            if( Simulator::self()->simState() < SIM_RUNNING ) //
            {
                Simulator::self()->addEvent( 1, this );
                //qDebug() << "    QemuDevice::runEvent re-scheduled, No event" << now/1000;
                return;
            }
        }
        nextTime = m_startTime + m_arena->simuTime;

        if( nextTime < now ){
            qDebug() << "QemuDevice::runEvent ERROR: overdue action"
                     << "requested_ps" << nextTime
                     << "current_ps" << now
                     << "action" << m_arena->simuAction
                     << "addr" << QString::number(m_arena->regAddr, 16)
                     << "data" << QString::number(m_arena->regData, 16)
                     << "qemuAction" << m_arena->qemuAction;
            return;
        }

        if( m_arena->simuAction )
        {
            //if( m_arena->simuAction == SIM_EVENT )qDebug() << "   QemuDevice::runEvent SIM_EVENT"<< now/1000;
            if     ( m_arena->simuAction == SIM_FREQ  ) updtFrequency();
            else if( m_arena->simuAction != SIM_EVENT ) doAction();

            m_arena->simuAction = 0;
            m_arena->simuTime = 0;

            if( nextTime == now ) runModuleEvent();
            else break;
        }
        //else qDebug() << "    QemuDevice::runEvent No action" << now/1000 << nextTime/1000;
        //m_arena->simuTime = 0;
    }
    //qDebug() << "QemuDevice::runEvent Next"<< nextTime;

    Simulator::self()->addEventAt( nextTime, this );
}

void QemuDevice::doAction()
{
    uint32_t address = m_arena->regAddr;
    //qDebug() << "   QemuDevice::doAction"<< QString::number( address, 16 ); //Simulator::self()->circTime();

    for( QemuModule* module : m_modules )
    {
        if( address < module->m_memStart
         || address > module->m_memEnd ) continue;

        //qDebug() << "   QemuDevice::doAction"<< module->m_name;
        m_eventModule = module;
        module->m_eventAddress = address;
        module->m_eventValue   = m_arena->regData;
        module->m_eventAction  = m_arena->simuAction;
        break;
    }
}

void QemuDevice::slotOpenTerm( int num )
{
    m_usarts.at(num-1)->openMonitor( findIdLabel(), num );
    //m_serialMon = num;
}

QString QemuDevice::serialPortName( int index ) const
{
    return "USART"+QString::number( index+1 );
}

void QemuDevice::slotLoad()
{
    QDir dir( m_lastFirmDir );
    if( !dir.exists() ) m_lastFirmDir = Circuit::self()->getFilePath();

    QString fileName = QFileDialog::getOpenFileName( nullptr, tr("Load Firmware"), m_lastFirmDir,
                                                    tr("All files (*.*);;Hex Files (*.hex)"));

    if( fileName.isEmpty() ) return; // User cancels loading

    setFirmware( fileName );
}

void QemuDevice::slotReload()
{
    if( !m_firmware.isEmpty() ) setFirmware( m_firmware );
    else QMessageBox::warning( 0, "QemuDevice::slotReload", tr("No File to reload ") );
}

void QemuDevice::setFirmware( QString file )
{
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    if( file.startsWith(":/") ) // Firmware embedded in a plugin: keep the resource path as is
    {
        m_firmware = file;
        m_firmPath = file;
        return;
    }
    QDir circuitDir  = QFileInfo( Circuit::self()->getFilePath() ).absoluteDir();
    m_firmware = circuitDir.relativeFilePath( file );
    m_firmPath = circuitDir.absoluteFilePath( file );
}

void QemuDevice::setPackageFile( QString package )
{
    if( !QFile::exists( package ) )
    {
        qDebug() <<"File does not exist:"<< package;
        return;
    }
    QString pkgText = fileToString( package, "QemuDevice::setPackageFile");
    QString pkgStr  = convertPackage( pkgText );
    m_isLS = package.endsWith("_LS.package");
    initPackage( pkgStr );
    setLogicSymbol( m_isLS );

    m_label.setPlainText( m_name );

    Circuit::self()->update();
}

void QemuDevice::contextMenu( QGraphicsSceneContextMenuEvent* event, QMenu* menu )
{
    //if( m_eMcu.flashSize() )
    {
        QAction* loadAction = menu->addAction( m_theme->icon(":/load.svg"),tr("Load firmware") );
        QObject::connect( loadAction, &QAction::triggered, [=](){ slotLoad(); } );

        QAction* reloadAction = menu->addAction( m_theme->icon(":/reload.svg"),tr("Reload firmware") );
        QObject::connect( reloadAction, &QAction::triggered, [=](){ slotReload(); } );

        menu->addSeparator();
    }

    //QAction* openRamTab = menu->addAction( m_theme->icon(":/terminal.svg"),tr("Open Mcu Monitor.") );
    //QObject::connect( openRamTab, &QAction::triggered, [=](){ slotOpenMcuMonitor(); } );

    if( m_usarts.size() )
    {
        QMenu* serMonMenu = menu->addMenu( m_theme->icon(":/serialterm.png"),tr("Open Serial Monitor.") );

        for( uint i=0; i<m_usarts.size(); ++i )
        {
            const int portNumber = i + 1;

            QAction* act = serMonMenu->addAction( serialPortName( int(i) ) );
            QObject::connect( act, &QAction::triggered, [=](){ slotOpenTerm( portNumber ); } );
        }
    }
    menu->addSeparator();
    Component::contextMenu( event, menu );
}

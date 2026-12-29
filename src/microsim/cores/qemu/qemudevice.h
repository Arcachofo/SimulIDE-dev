/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QProcess>
#include <QHash>
#include <QFile>
#include <QFileInfo>

#include "chip.h"

/// Returns true if the file is a complete SPI flash image for a device:
///  - it is a .bin file whose size is one of the accepted flash sizes,
///  - it has a bootloader header (0xE9) at bootOffset (0x1000 on ESP32, 0x0 otherwise),
///  - it has an application header (0xE9) at 0x10000.
/// QEMU checks the size again and assumes the content is valid.
inline bool isFullFlashImage( const QString& path, qint64 bootOffset, const QList<qint64>& sizes )
{
    if( !path.endsWith( ".bin", Qt::CaseInsensitive ) ) return false;

    QFileInfo fi( path );
    if( !fi.exists() || !sizes.contains( fi.size() ) ) return false;

    QFile file( path );
    if( !file.open( QIODevice::ReadOnly ) ) return false;

    auto headerAt = [&]( qint64 offset ) -> bool {
        if( !file.seek( offset ) ) return false;
        char byte = 0;
        return file.read( &byte, 1 ) == 1 && static_cast<uint8_t>( byte ) == 0xE9;
    };

    return headerAt( bootOffset ) && headerAt( 0x10000 );
}

typedef struct qemuArena{
    uint64_t simuTime;    // in ps
    uint64_t qemuTime;    // in ps
    uint64_t regData;
    uint64_t regAddr;
    uint64_t irqNumber;
    uint64_t irqLevel;
    uint64_t simuAction;
    uint64_t qemuAction;
    uint64_t running;
    int64_t  loop_timeout_ns;
    double   ps_per_inst;
    uint64_t i2cRxData[2];  // Last byte received by a SimulIDE TWI bridge
    uint64_t i2cRxReady[2]; // Set after i2cRxData is published
    uint64_t gpioIn;        // GPIO input levels published by SimulIDE
    uint64_t gpioSeq;       // Incremented after each gpioIn update

} qemuArena_t;

enum simuAction{
    SIM_NONE=0,
    SIM_READ,
    SIM_WRITE,
    SIM_FREQ,
    SIM_INTERRUPT,
    SIM_I2C=10,
    SIM_SPI,
    SIM_USART,
    SIM_TIMER,
    SIM_GPIO_IN,
    SIM_EVENT=1<<7
};


class IoPin;
class QemuModule;
class QemuUsart;
class QemuTimer;
class QemuTwi;
class QemuSpi;
class LibraryItem;

// Factory for a device family. device is the device name, e.g. "STM32F103C8"
typedef Component* (*createDevicePtr)( QString type, QString id, QString device );

class MAINMODULE_EXPORT QemuDevice : public Chip
{
    public:
        QemuDevice( QString type, QString id );
        ~QemuDevice();

        void initialize() override;
        void stamp() override;
        //void updateStep() override;
        void voltChanged() override;
        void runEvent() override;

        QString firmware() { return m_firmware; }
        void setFirmware( QString file );

        QString extraArgs()  { return m_extraArgs; }
        void setExtraArgs( QString a ){ m_extraArgs = a; }

        void setPackageFile( QString package );

        std::vector<uint32_t>* getIoMem() { return &m_ioMem; }
        volatile qemuArena_t* getArena() { return m_arena; }

        void slotLoad();
        void slotReload();
        void slotOpenTerm( int num );

        void addModule( QemuModule* m ) { m_modules.append( m ); }

        bool launched() { return m_qemuLaunched; }

  static QemuDevice* self() { return m_pSelf; }
 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

 // Register a device family by device-name prefix (e.g. "STM32").
 // Used by plugins. construct() returns nullptr for unregistered families.
 static void registerDevice( QString prefix, createDevicePtr factory );

    protected:
 static QemuDevice* m_pSelf;
 static QHash<QString, createDevicePtr> m_devices;

        void runQemu();
        void stopQemu();
        void restart();
        void qemuFailed( QString error );
        virtual bool createArgs(){ return false;}
        virtual QString serialPortName( int index ) const;

        virtual void doAction();
        virtual void updtFrequency()=0;

        void runModuleEvent();

        void contextMenu( QGraphicsSceneContextMenuEvent* e, QMenu* m ) override;

        QString m_lastFirmDir;  // Last firmware folder used
        QString m_firmware;
        QString m_firmPath;
        QString m_executable;
        QString m_packageFile;

        QString m_extraArgs;

        volatile qemuArena_t* m_arena;

        QemuModule* m_dummyModule;
        QemuModule* m_eventModule;
        uint64_t m_restart;   // Reset pin released: waiting for GUI thread to start Qemu
        uint64_t m_startTime; // Circuit time when Qemu started: Qemu time starts at 0

        uint32_t m_ioMemStart;

        int m_gpioSize;
        std::vector<IoPin*> m_ioPin;
        IoPin* m_rstPin;

        QString m_shMemKey;
        int64_t m_shMemId;

        void* m_wHandle;

        QProcess m_qemuProcess;
        QStringList m_arguments;

        uint8_t m_portN;
        uint8_t m_usartN;
        uint8_t m_timerN;
        uint8_t m_i2cN;
        uint8_t m_spiN;
        uint8_t m_adcN;
        uint8_t m_dacN;

        bool m_qemuLaunched;

        std::vector<QemuTwi*>   m_i2cs;
        std::vector<QemuSpi*>   m_spis;
        std::vector<QemuUsart*> m_usarts;
        std::vector<QemuTimer*> m_timers;
        std::vector<uint32_t>   m_ioMem;

        QList<QemuModule*> m_modules;
};

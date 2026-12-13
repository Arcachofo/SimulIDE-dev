/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <cstdint>

#include <QString>
#include <QList>
#include <QPoint>

class Mcu;
class eMcu;
class Component;
class IoPin;
class QDomElement;
class McuPrescaled;
class McuModule;
class Interrupt;
class McuPort;
class McuTwi;
class McuSpi;
class McuEeprom;
class McuIntOsc;
class McuTimer;
class McuUsart;
class McuAdc;
class McuDac;
class McuComp;
class McuVref;
class McuWdt;
class McuOcm;
class McuOcUnit;
class McuIcUnit;
class McuSleep;
class ScriptPerif;
class DisplayArea;
class Cpu8bits;

class MAINMODULE_EXPORT McuCreator
{
    public:
        McuCreator();
        virtual ~McuCreator();

        static int createMcu( Mcu* mcuComp, QString name );
        static void registerMcuCreator( QString corePrefix, McuCreator* creator );
        static IoPin* createResetPin( int angle, QPoint pos, QString id, int index, Component* parent );

    protected:
        static int processFile( QString fileName );

        static McuCreator* findMcuCreator( QString core );
        virtual Cpu8bits* createCore( eMcu* eMcu );

        virtual void createCfgWord( QDomElement* e ) {;}
        virtual void createCcpUnit( QDomElement* c ) {;}
        virtual void createMsspUnit( QDomElement* c ){;}

        virtual void createDataBlock( QDomElement* d );
        virtual void createRegisters( QDomElement* e );
        virtual void getRegisters( QDomElement* e, uint16_t offset=0 );
        virtual void createProgBlock( QDomElement* p );
        virtual void createInterrupts( QDomElement* i );
        virtual void createMcuPort( QDomElement* p );
        virtual void createIoPort( QDomElement* p );
        virtual void createTimer( QDomElement* t );
        virtual void createOcm( QDomElement* e );
        virtual void createUsart( QDomElement* u );
        virtual void createTcp( QDomElement* e );
        virtual void createUsi( QDomElement* e ){;}
        virtual void createDisplay( QDomElement* e );
        virtual void createStack( QDomElement* s );
        virtual void createInterrupt( QDomElement* el );
        virtual void setInterrupt( QString intName, McuModule* module );
        virtual void setConfigRegs( QDomElement* u, McuModule* module );
        virtual void setPrescalers( QString pr, McuPrescaled* module );
        virtual void createProgMem( uint32_t size );
        virtual void createDataMem( uint32_t size );
        virtual void createRomMem( uint32_t size );
        virtual void createEeprom( QDomElement* e );
        virtual void createIntOsc( QDomElement* p );
        virtual void createTwi( QDomElement* e );
        virtual void createSpi( QDomElement* e );
        virtual void createAdc( QDomElement* e );
        virtual void createDac( QDomElement* e );
        virtual void createAcomp( QDomElement* e );
        virtual void createVref( QDomElement* e );
        virtual void createWdt( QDomElement* e );
        virtual void createSleep( QDomElement* e );


        virtual int progMemValue(){ return 0xFFFF; }
        virtual IoPin*     newResetPin( int angle, QPoint pos, QString id, int index, Component* parent );
        virtual McuEeprom* newEeprom( QString name )              { return nullptr; }
        virtual McuIntOsc* newIntOsc( QString name, QString type ){ return nullptr; }
        virtual McuPort*   newMcuPort( QString name )             { return nullptr; }
        virtual McuTimer*  newTimer( QString name, int type )     { return nullptr; }
        virtual McuUsart*  newUsart( QString name, int number )   { return nullptr; }
        virtual McuTwi*    newTwi( QString name )                 { return nullptr; }
        virtual McuSpi*    newSpi( QString name )                 { return nullptr; }
        virtual McuAdc*    newAdc( QString name, int type )       { return nullptr; }
        virtual McuDac*    newDac( QString name )                 { return nullptr; }
        virtual McuComp*   newAcomp( QString name , int type)     { return nullptr; }
        virtual McuVref*   newVref( QString name )                { return nullptr; }
        virtual McuWdt*    newWdt( QString name , int type)       { return nullptr; }
        virtual McuSleep*  newSleep( QString name )               { return nullptr; }
        virtual Interrupt* newInterrupt( QString iN, uint16_t iV ){ return nullptr; }
        virtual McuOcm*    newOcm( QString name )                 { return nullptr; }
        virtual McuOcUnit* newOcUnit( QString name )              { return nullptr; }
        virtual McuIcUnit* newIcUnit( QString name )              { return nullptr; }

        virtual void connectPortInReg( McuPort* port, uint16_t addr ){;}
        virtual void watchIntFlag( Interrupt* iv, QString flag );

        static QString m_CompName;
        static QString m_basePath;
        static QString m_core;
        static QString m_txRegName;

        static bool m_newStack;
        static QDomElement m_stackEl;
        static Mcu* m_mcuComp;
        static eMcu* m_eMcu;

        static McuTwi* m_twi;
        static McuSpi* m_spi;
        static QList<DisplayArea*> m_displays;

        static bool m_console;

        static std::vector<ScriptPerif*> m_scriptPerif;

        static McuCreator* m_creator;
        static QMap<QString, McuCreator*> m_mcuCreators;
};

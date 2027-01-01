/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcucreator.h"


class Pic18Ccp;

class PicCreator : public McuCreator
{
    public:
        PicCreator();
        ~PicCreator();

        void createCfgWord( QDomElement* e ) override;
        void createCcpUnit( QDomElement* c ) override;
        void createMsspUnit( QDomElement* c ) override;
        void createInterrupt( QDomElement* el ) override;
        void watchIntFlag( Interrupt* iv, QString flag ) override;
        Cpu8bits* createCore( eMcu* eMcu ) override;

        Pic18Ccp* m_ccp2 = nullptr; // PIC18: CCP2MX

        int progMemValue();
        McuEeprom* newEeprom( QString name );
        McuIntOsc* newIntOsc( QString name, QString type );
        McuPort*   newMcuPort( QString name );
        McuTimer*  newTimer( QString name, int type );
        McuUsart*  newUsart( QString name, int number );
        McuTwi*    newTwi( QString name );
        McuSpi*    newSpi( QString name );
        McuAdc*    newAdc( QString name, int type );
        McuDac*    newDac( QString name );
        McuComp*   newAcomp( QString name, int type );
        McuVref*   newVref( QString name );
        McuWdt*    newWdt( QString name, int type );
        McuSleep*  newSleep( QString name );
        Interrupt* newInterrupt( QString intName, uint16_t intVector );
};

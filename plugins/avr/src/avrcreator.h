/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcucreator.h"

class AvrCreator : public McuCreator
{
    public:
        AvrCreator();
        ~AvrCreator();

        Cpu8bits* createCore( eMcu* eMcu ) override;

    protected:
        void createUsi( QDomElement* e ) override;
        void connectPortInReg( McuPort* port, uint16_t addr ) override;
        void watchIntFlag( Interrupt* iv, QString flag ) override;
        Interrupt* newInterrupt( QString name, uint16_t vector ) override;

        IoPin* newResetPin( int angle, QPoint pos, QString id, int index, Component* parent ) override;
        McuEeprom* newEeprom( QString name ) override;
        McuIntOsc* newIntOsc( QString name, QString type ) override;
        McuPort*   newMcuPort( QString name ) override;
        McuTimer*  newTimer( QString name, int type ) override;
        McuOcm*    newOcm( QString name ) override;
        McuOcUnit* newOcUnit( QString name ) override;
        McuIcUnit* newIcUnit( QString name ) override;
        McuUsart*  newUsart( QString name, int number ) override;
        McuTwi*    newTwi( QString name ) override;
        McuSpi*    newSpi( QString name ) override;
        McuAdc*    newAdc( QString name, int type ) override;
        McuComp*   newAcomp( QString name, int type ) override;
        McuWdt*    newWdt( QString name, int type ) override;
        McuSleep*  newSleep( QString name ) override;
};

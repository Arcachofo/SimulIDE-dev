/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuspi.h"

class eMcu;

class AvrSpi : public McuSpi
{
    public:
        AvrSpi( eMcu* mcu, QString name );
        ~AvrSpi();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void sleep( int mode ) override;
        virtual void voltChanged() override;

        virtual void setMode( spiMode_t mode ) override;
        virtual void ssChanged( bool enable ) override;
        virtual void configureA( uint8_t newSPCR ) override;
        virtual void writeStatus( uint8_t newSPSR ) override;
        virtual void writeSpiReg( uint8_t newSPDR ) override;
        virtual void endTransaction() override;

    protected:
        void updateSpeed();
        bool byteInProgress();

        void statusRead( uint8_t );
        void dataRead( uint8_t );
        void clearFlags();

        bool m_speed2x;

        uint8_t m_flagsRead; // SPIF and WCOL read as 1: cleared at next access to SPDR

        regBits_t m_SPR;
        regBits_t m_SPE;
        regBits_t m_DORD;
        regBits_t m_MSTR;
        regBits_t m_CPOL;
        regBits_t m_CPHA;
        regBits_t m_SPI2X;
        regBits_t m_SPIF;
        regBits_t m_WCOL;
};

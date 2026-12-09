/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#ifndef PIC12CORE_H
#define PIC12CORE_H

#include "picmrcore.h"

class Pic12Core : public PicMrCore
{
    public:
        Pic12Core( eMcu* mcu );
        ~Pic12Core();

        virtual void runStep() override;

    protected:
        virtual void setBank( uint8_t bank ) override { PicMrCore::setBank( bank ); }
        virtual void setPage( uint8_t page ) { m_page = page<<4; }
        virtual void decode( uint16_t instr ) override;

        void TRIS();
        virtual void GOTO( uint16_t k ) override;
        virtual void CALL( uint16_t k ) override;

        uint16_t m_TRISaddr;

        regBits_t m_pageBits;
        uint16_t  m_page;

        virtual uint8_t GET_RAM( uint16_t addr ) override //
        {
            addr = m_mcu->getMapperAddr( addr+m_bank );

            if( addr == 0 ) addr = getINDF();// INDF
            return Mcu8bits::GET_RAM( addr );
        }

        virtual void SET_RAM( uint16_t addr, uint8_t v ) override //
        {
            addr = m_mcu->getMapperAddr( addr+m_bank );

            if( addr == m_PCLaddr )
            {
                setPC( v + m_page ); // Writing to PCL
            }
            else if( addr == 0 ) addr = *m_FSR;      // INDF

            Mcu8bits::SET_RAM( addr, v );
        }

        inline uint16_t getINDF()
        {
            uint16_t  addr = *m_FSR;
            return addr;
        }

};

#endif

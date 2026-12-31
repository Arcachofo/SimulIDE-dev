/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <vector>

#include "mcu8bits.h"
#include "pic18interrupt.h"

// PIC18 STATUS register bits (PIC18F4520 DS39631, Register 5-2):
// bit0 C, bit1 DC, bit2 Z, bit3 OV, bit4 N. Bits 7-5 unimplemented.
// (TO/PD status lives in RCON on PIC18, not in STATUS.)
enum {
    P18C = 0, P18DC, P18Z, P18OV, P18N
};

class Pic18Core : public Mcu8bits
{
    public:
        Pic18Core( eMcu* mcu );
        ~Pic18Core();

        virtual void reset() override;
        virtual void runStep() override;

        virtual uint RET_ADDR() override;

        // Interrupt helper interface used by Pic18Interrupt
        bool     isHighPriority( Pic18Interrupt* iv );
        bool     globalSatisfied( Pic18Interrupt* iv );
        void     updateGlobals( uint8_t val = 0 );
        void     updatePriorities( uint8_t val = 0 );
        void     saveContext();
        void     restoreContext();
        void     enterInterrupt( bool high );  // clear GIEH/GIEL in INTCON, disable host
        void     exitInterrupt( bool high );   // restore GIEH/GIEL in INTCON
        bool     ipenEnabled();

    protected:
        virtual void decode( uint16_t instr );
        virtual void setPC( uint32_t pc ) override;   // pc is a WORD index (host convention)

        virtual void PUSH_STACK( uint32_t addr ) override;
        virtual uint32_t POP_STACK() override;

        virtual uint8_t GET_RAM( uint16_t addr ) override;
        virtual void    SET_RAM( uint16_t addr, uint8_t v ) override;

        // --- memory helpers ---
        uint16_t mapAddr( uint16_t addr );
        uint16_t resolveAddr( uint8_t f, uint8_t a );
        uint8_t  rawRead( uint16_t phys );
        void     rawWrite( uint16_t phys, uint8_t v );
        uint16_t beginAccess( uint8_t f, uint8_t a ); // returns effective phys, remembers post-inc/dec
        void     endAccess();
        void     syncStackRegs();
        void     syncStackFromRegs();

        uint16_t getFSR( int n );
        void     setFSR( int n, uint16_t v );
        uint32_t tblPtr();
        void     setTblPtr( uint32_t ptr );
        void     setBSR( uint8_t v ) { m_bsr = v & 0x0F; }
        uint8_t* regPtr( const char* name );

        // --- ALU helpers (set C,DC,Z,OV,N) ---
        uint8_t add( uint8_t v1, uint8_t v2, uint8_t cy );
        uint8_t sub( uint8_t v1, uint8_t v2, uint8_t bw ); // C = no-borrow
        void    setZN( uint8_t v );
        void    setValue( uint8_t f, uint8_t a, uint8_t d, uint8_t v, uint16_t phys );

        void incDefault()
        {
            setPC( m_PC + 1 );
            m_mcu->cyclesDone += 1;
        }
        uint16_t fetchSecondWord() // consume 2nd word of a 2-word instruction
        {
            uint16_t w2 = m_progMem[m_PC];
            incDefault();
            return w2;
        }
        void skipNext();            // skip following instruction (1 or 2 words), +1/+2 cycles
        static bool isTwoWordFirst( uint16_t w );

        // --- instruction implementations ---
        // Byte-oriented: f, a given; d = destination (0 WREG, 1 f)
        void doByteOp( uint8_t op, uint8_t f, uint8_t d, uint8_t a );

        void RETURNs( uint8_t s );
        void RETFIEs( uint8_t s );
        void SLEEPins();
        void CLRWDTins();

        // Register pointers (may be nullptr if XML lacks the reg)
        uint8_t* m_WREG;
        uint8_t* m_BSR;
        uint8_t* m_STKPTR;
        uint8_t* m_TOSL;
        uint8_t* m_TOSH;
        uint8_t* m_TOSU;
        uint8_t* m_PRODL;
        uint8_t* m_PRODH;
        uint8_t* m_TABLAT;
        uint8_t* m_TBLPTRL;
        uint8_t* m_TBLPTRH;
        uint8_t* m_TBLPTRU;
        uint8_t* m_INTCON;
        uint8_t* m_RCON;
        uint8_t* m_FSR_L[3];
        uint8_t* m_FSR_H[3];
        uint8_t m_WREG_SHAD;     // FAST shadow context (not data-addressable on PIC18)
        uint8_t m_STATUS_SHAD;
        uint8_t m_BSR_SHAD;

        uint16_t m_PCLaddr;
        uint16_t m_PCLATHaddr;
        uint16_t m_PCLATUaddr;
        uint16_t m_STATUSaddr;
        uint16_t m_STKPTRaddr;
        uint16_t m_TOSLaddr, m_TOSHaddr, m_TOSUaddr;
        uint16_t m_INTCONaddr;
        uint16_t m_PIE1addr, m_PIE2addr, m_IPR1addr, m_IPR2addr;
        uint16_t m_INTCON2addr, m_INTCON3addr, m_RCONaddr;
        uint16_t m_INDFaddr[3];
        uint16_t m_PLUSWaddr[3];
        uint16_t m_PREINCaddr[3];
        uint16_t m_POSTDECaddr[3];
        uint16_t m_POSTINCaddr[3];

        uint8_t  m_bsr;
        uint8_t  m_accessLimit;     // f < accessLimit+... Access Bank RAM size (0x80 on 4520)
        uint32_t m_stack[31];       // WORD addresses
        uint8_t  m_stkPtr;          // number of entries (0..31)
        bool     m_stkFull;
        bool     m_stkUnf;

        int      m_accFsr;          // pending post-inc/dec FSR index (-1 = none)
        int      m_accMode;         // 0 none, +1 post-inc, -1 post-dec

        regBits_t m_GIEHbits;
        regBits_t m_GIELbits;
        regBits_t m_IPENbits;

        std::vector<Pic18Interrupt*> m_ints;
};

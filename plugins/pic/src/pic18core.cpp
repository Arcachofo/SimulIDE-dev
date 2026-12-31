/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/
//
// PIC18 (18F4520) core: 16-bit instruction words, some 2-word instructions,
// byte-addressed 21-bit PC, Access Bank + BSR banking, FSR0/1/2 indirect
// addressing, 31-level hardware stack, dual-priority interrupts.
//
// Internal convention (host-wide in SimulIDE): m_PC, stack entries and
// interrupt vectors are WORD indexes into m_progMem. Byte addresses are
// reconstructed only for PCL/PCLATH/PCLATU, TBLPTR and CALL/GOTO targets.
//
// Encoding reference: PIC18F4520 datasheet DS39631, instruction set summary.
// Byte-oriented ops: bits15-12 major, bits11-10 sub-op, bit9 d, bit8 a, f.
// STATUS bits: C0 DC1 Z2 OV3 N4. TO/PD are RCON bits 3/2 (NOT_TO/NOT_PD).

#include "pic18core.h"
#include "datautils.h"
#include "regwatcher.h"
#include "e_mcu.h"
#include "mcuinterrupts.h"

Pic18Core::Pic18Core( eMcu* mcu )
         : Mcu8bits( mcu )
{
    m_WREG     = regPtr("WREG");
    m_BSR      = regPtr("BSR");
    m_STKPTR   = regPtr("STKPTR");
    m_TOSL     = regPtr("TOSL");
    m_TOSH     = regPtr("TOSH");
    m_TOSU     = regPtr("TOSU");
    m_PRODL    = regPtr("PRODL");
    m_PRODH    = regPtr("PRODH");
    m_TABLAT   = regPtr("TABLAT");
    m_TBLPTRL  = regPtr("TBLPTRL");
    m_TBLPTRH  = regPtr("TBLPTRH");
    m_TBLPTRU  = regPtr("TBLPTRU");
    m_INTCON   = regPtr("INTCON");
    m_RCON     = regPtr("RCON");
    m_WREG_SHAD   = regPtr("WREG_SHAD");
    m_STATUS_SHAD = regPtr("STATUS_SHAD");
    m_BSR_SHAD    = regPtr("BSR_SHAD");

    static const char* fsrL[3] = { "FSR0L", "FSR1L", "FSR2L" };
    static const char* fsrH[3] = { "FSR0H", "FSR1H", "FSR2H" };
    static const char* indf[3]  = { "INDF0", "INDF1", "INDF2" };
    static const char* plusw[3] = { "PLUSW0", "PLUSW1", "PLUSW2" };
    static const char* preinc[3]= { "PREINC0", "PREINC1", "PREINC2" };
    static const char* postdec[3]={ "POSTDEC0", "POSTDEC1", "POSTDEC2" };
    static const char* postinc[3]={ "POSTINC0", "POSTINC1", "POSTINC2" };
    for( int i=0; i<3; ++i ){
        m_FSR_L[i] = regPtr( fsrL[i] );
        m_FSR_H[i] = regPtr( fsrH[i] );
        m_INDFaddr[i]    = mcu->getRegAddress( indf[i] );
        m_PLUSWaddr[i]   = mcu->getRegAddress( plusw[i] );
        m_PREINCaddr[i]  = mcu->getRegAddress( preinc[i] );
        m_POSTDECaddr[i] = mcu->getRegAddress( postdec[i] );
        m_POSTINCaddr[i] = mcu->getRegAddress( postinc[i] );
    }

    m_PCLaddr    = mcu->getRegAddress("PCL");
    m_PCLATHaddr = mcu->getRegAddress("PCLATH");
    m_PCLATUaddr = mcu->getRegAddress("PCLATU");
    m_STATUSaddr = mcu->getRegAddress("STATUS");
    m_STKPTRaddr = mcu->getRegAddress("STKPTR");
    m_TOSLaddr   = mcu->getRegAddress("TOSL");
    m_TOSHaddr   = mcu->getRegAddress("TOSH");
    m_TOSUaddr   = mcu->getRegAddress("TOSU");
    m_PIE1addr   = mcu->getRegAddress("PIE1");
    m_PIE2addr   = mcu->getRegAddress("PIE2");
    m_IPR1addr   = mcu->getRegAddress("IPR1");
    m_IPR2addr   = mcu->getRegAddress("IPR2");
    m_INTCON2addr = mcu->getRegAddress("INTCON2");
    m_INTCON3addr = mcu->getRegAddress("INTCON3");
    m_RCONaddr    = mcu->getRegAddress("RCON");
    m_INTCONaddr  = mcu->getRegAddress("INTCON");

    m_bsr = 0;
    m_stkPtr = 0;
    m_stkFull = false;
    m_stkUnf  = false;
    m_accFsr = -1;
    m_accMode = 0;

    // Access Bank RAM size: lowest SFR (PORTA on 4520 = 0xF80) => 0x80.
    uint16_t lowSfr = mcu->getRegAddress("PORTA");
    m_accessLimit = (lowSfr != 0xFFFF) ? (lowSfr & 0xFF) : 0x60;
    if( m_accessLimit == 0 ) m_accessLimit = 0x60;

    watchBitNames( "BSR0,BSR1,BSR2,BSR3", R_WRITE, this, &Pic18Core::setBSR, mcu );

    m_GIEHbits = getRegBits( "GIEH", mcu );
    m_GIELbits = getRegBits( "GIEL", mcu );
    m_IPENbits = getRegBits( "IPEN", mcu );

    watchBitNames( "GIEH,GIEL", R_WRITE, this, &Pic18Core::updateGlobals, mcu );
    watchBitNames( "IPEN", R_WRITE, this, &Pic18Core::updateGlobals, mcu );
    watchRegNames( "IPR1,IPR2,INTCON2,INTCON3", R_WRITE, this, &Pic18Core::updatePriorities, mcu );
    watchRegNames( "PIE1,PIE2", R_WRITE, this, &Pic18Core::updateGlobals, mcu );

    // Collect Pic18 interrupts and bind their IP (priority) bit.
    static const char* intNames[20] = {
        "INT", "RB", "TMR0", "INT1", "INT2",
        "TMR1", "TMR2", "CCP1", "SSP", "USART_T",
        "USART_R", "AD", "PSP", "CCP2", "TMR3",
        "HLVD", "BCL", "EE", "CM", "OSCF"
    };
    static const char* ipBits[20] = {
        "INT0IP", "RBIP", "TMR0IP", "INT1IP", "INT2IP",
        "TMR1IP", "TMR2IP", "CCP1IP", "SSPIP", "TXIP",
        "RCIP", "ADIP", "PSPIP", "CCP2IP", "TMR3IP",
        "HLVDIP", "BCLIP", "EEIP", "CMIP", "OSCFIP"
    };
    for( int i=0; i<20; ++i ){
        Interrupt* iv = mcu->interrupts()->getInterrupt( intNames[i] );
        if( !iv ) continue;
        Pic18Interrupt* piv = dynamic_cast<Pic18Interrupt*>( iv );
        if( !piv ) continue;
        piv->setIpBits( getRegBits( ipBits[i], mcu ) );
        m_ints.push_back( piv );
    }

    syncStackRegs();
}
Pic18Core::~Pic18Core() {}

uint8_t* Pic18Core::regPtr( const char* name )
{
    return m_mcu->regExist( name ) ? m_mcu->getReg( name ) : nullptr;
}

void Pic18Core::reset()
{
    Cpu8bits::reset();

    m_bsr = 0;
    m_stkPtr = 0;
    m_stkFull = false;
    m_stkUnf = false;
    m_accFsr = -1;
    m_accMode = 0;

    if( m_WREG ) *m_WREG = 0;
    syncStackRegs();
    setPC( 0 );
    updateGlobals( 0 );
    updatePriorities( 0 );
}

void Pic18Core::setPC( uint32_t pc )
{
    m_PC = pc & 0xFFFFF;                    // 21-bit byte PC => 20-bit word index
    uint32_t bytePc = m_PC << 1;
    if( m_PCLaddr    != 0xFFFF ) m_dataMem[m_PCLaddr]    =  bytePc        & 0xFF;
    if( m_PCLATHaddr != 0xFFFF ) m_dataMem[m_PCLATHaddr] = (bytePc >>  8) & 0xFF;
    if( m_PCLATUaddr != 0xFFFF ) m_dataMem[m_PCLATUaddr] = (bytePc >> 16) & 0xFF;
}

uint Pic18Core::RET_ADDR()
{
    return m_stkPtr ? m_stack[m_stkPtr-1] : m_RET_ADDR;
}

// ---------------------------------------------------------------- stack
void Pic18Core::syncStackRegs()
{
    if( m_STKPTR ) *m_STKPTR = (m_stkPtr & 0x1F) | (m_stkFull ? 0x80 : 0) | (m_stkUnf ? 0x40 : 0);
    uint32_t byteTos = (m_stkPtr ? m_stack[m_stkPtr-1] : 0) << 1;
    if( m_TOSL ) *m_TOSL =  byteTos        & 0xFF;
    if( m_TOSH ) *m_TOSH = (byteTos >>  8) & 0xFF;
    if( m_TOSU ) *m_TOSU = (byteTos >> 16) & 0x1F;
}

void Pic18Core::syncStackFromRegs()
{
    if( !m_STKPTR || !m_TOSL || !m_TOSH || !m_TOSU ) return;
    m_stkFull = *m_STKPTR & 0x80;
    m_stkUnf  = *m_STKPTR & 0x40;
    uint8_t sp = *m_STKPTR & 0x1F;
    if( sp > 31 ) sp = 31;
    uint32_t byteTos = ((*m_TOSU & 0x1F) << 16) | (uint32_t(*m_TOSH) << 8) | *m_TOSL;
    if( sp == 0 ){ m_stkPtr = 0; return; }
    if( sp < m_stkPtr ) m_stkPtr = sp;
    else if( sp > m_stkPtr ){
        for( uint8_t i=m_stkPtr; i<sp; ++i ) m_stack[i] = byteTos >> 1;
        m_stkPtr = sp;
    }
    m_stack[m_stkPtr-1] = byteTos >> 1;
}

void Pic18Core::PUSH_STACK( uint32_t addr )
{
    if( m_stkPtr >= 31 ){                    // overflow: lose oldest entry
        m_stkFull = true;
        for( int i=0; i<30; ++i ) m_stack[i] = m_stack[i+1];
        m_stack[30] = addr;
    }else m_stack[m_stkPtr++] = addr;
    syncStackRegs();
}

uint32_t Pic18Core::POP_STACK()
{
    if( m_stkPtr == 0 ){
        m_stkUnf = true;
        syncStackRegs();
        return 0;
    }
    uint32_t v = m_stack[--m_stkPtr];
    syncStackRegs();
    return v;
}

// ---------------------------------------------------------------- memory
uint16_t Pic18Core::mapAddr( uint16_t addr ) { return m_mcu->getMapperAddr( addr ); }

uint16_t Pic18Core::resolveAddr( uint8_t f, uint8_t a )
{
    if( a == 0 ) return (f < m_accessLimit) ? f : (0xF00 | f);   // Access Bank
    return ((m_bsr & 0x0F) << 8) | f;                            // Banked via BSR
}

// kind: 0 INDF, 1 PLUSW, 2 PREINC, 3 POSTDEC, 4 POSTINC ; -1 = not indirect
static int indirectKindAt( uint16_t phys, uint16_t* tab0, uint16_t* tab1,
                           uint16_t* tab2, uint16_t* tab3, uint16_t* tab4, int &n )
{
    uint16_t* tabs[5] = { tab0, tab1, tab2, tab3, tab4 };
    for( int k=0; k<5; ++k )
        for( int i=0; i<3; ++i )
            if( tabs[k][i] != 0xFFFF && phys == tabs[k][i] ){ n = i; return k; }
    return -1;
}

uint8_t Pic18Core::rawRead( uint16_t phys )
{
    return Mcu8bits::GET_RAM( mapAddr( phys ) );
}

void Pic18Core::rawWrite( uint16_t phys, uint8_t v )
{
    phys = mapAddr( phys );

    if( phys == m_PCLaddr ){
        uint32_t bytePc = v;
        if( m_PCLATHaddr != 0xFFFF ) bytePc |= uint32_t(m_dataMem[m_PCLATHaddr]) << 8;
        if( m_PCLATUaddr != 0xFFFF ) bytePc |= uint32_t(m_dataMem[m_PCLATUaddr] & 0x1F) << 16;
        Mcu8bits::SET_RAM( phys, v );
        setPC( bytePc >> 1 );            // writing PCL jumps (bit0 unimplemented)
        return;
    }

    bool stackReg = (phys == m_STKPTRaddr || phys == m_TOSLaddr ||
                     phys == m_TOSHaddr   || phys == m_TOSUaddr );
    Mcu8bits::SET_RAM( phys, v );
    if( stackReg ) syncStackFromRegs();

    // Watchers fire inside writeReg() BEFORE the new byte is stored, so
    // updateGlobals()/updatePriorities() (which read RAM) would see the
    // old value. Re-evaluate them here, after the store.
    if( phys == m_INTCONaddr || phys == m_RCONaddr ||
        phys == m_PIE1addr   || phys == m_PIE2addr ) updateGlobals( 0 );
    else if( phys == m_IPR1addr   || phys == m_IPR2addr ||
             phys == m_INTCON2addr || phys == m_INTCON3addr ) updatePriorities( 0 );
}

uint16_t Pic18Core::getFSR( int n )
{
    uint16_t lo = m_FSR_L[n] ? *m_FSR_L[n] : 0;
    uint16_t hi = m_FSR_H[n] ? *m_FSR_H[n] : 0;
    return lo | ((hi & 0x0F) << 8);
}

void Pic18Core::setFSR( int n, uint16_t v )
{
    if( m_FSR_L[n] ) *m_FSR_L[n] =  v       & 0xFF;
    if( m_FSR_H[n] ) *m_FSR_H[n] = (v >> 8) & 0x0F;
}

// Compute effective address of an indirect slot. PREINC applies its
// decrement immediately; POSTINC/POSTDEC are applied by the caller/endAccess.
uint16_t Pic18Core::beginAccess( uint8_t f, uint8_t a )
{
    uint16_t phys = mapAddr( resolveAddr( f, a ) );
    m_accFsr = -1;
    m_accMode = 0;

    int n = -1;
    int kind = indirectKindAt( phys, m_INDFaddr, m_PLUSWaddr, m_PREINCaddr,
                               m_POSTDECaddr, m_POSTINCaddr, n );
    if( kind < 0 ) return phys;

    uint16_t fsr = getFSR( n );
    switch( kind ){
        case 0: break;                                   // INDFn
        case 1: fsr = (fsr + int8_t(*m_WREG)) & 0xFFF;   // PLUSWn
                return mapAddr( fsr );
        case 2: fsr = (fsr - 1) & 0xFFF;                 // PREINCn
                setFSR( n, fsr );
                return mapAddr( fsr );
        case 3: m_accFsr = n; m_accMode = -1; break;     // POSTDECn
        case 4: m_accFsr = n; m_accMode =  1; break;     // POSTINCn
    }
    return mapAddr( fsr );
}

void Pic18Core::endAccess()
{
    if( m_accFsr >= 0 ){
        setFSR( m_accFsr, (getFSR( m_accFsr ) + m_accMode) & 0xFFF );
        m_accFsr = -1;
        m_accMode = 0;
    }
}

uint8_t Pic18Core::GET_RAM( uint16_t addr )
{
    // addr is a physical (already resolved) address.
    uint16_t p = mapAddr( addr );
    m_accFsr = -1; m_accMode = 0;
    int n = -1;
    int kind = indirectKindAt( p, m_INDFaddr, m_PLUSWaddr, m_PREINCaddr,
                               m_POSTDECaddr, m_POSTINCaddr, n );
    uint8_t v;
    if( kind < 0 ){ v = rawRead( p ); return v; }
    uint16_t fsr = getFSR( n );
    uint16_t eff;
    switch( kind ){
        case 1: eff = (fsr + int8_t(*m_WREG)) & 0xFFF; v = rawRead( eff ); return v;
        case 2: fsr = (fsr - 1) & 0xFFF; setFSR( n, fsr ); return rawRead( fsr );
        case 3: v = rawRead( fsr ); setFSR( n, (fsr - 1) & 0xFFF ); return v;
        case 4: v = rawRead( fsr ); setFSR( n, (fsr + 1) & 0xFFF ); return v;
        default: return rawRead( fsr );                  // INDFn
    }
}

void Pic18Core::SET_RAM( uint16_t addr, uint8_t v )
{
    uint16_t p = mapAddr( addr );
    int n = -1;
    int kind = indirectKindAt( p, m_INDFaddr, m_PLUSWaddr, m_PREINCaddr,
                               m_POSTDECaddr, m_POSTINCaddr, n );
    if( kind < 0 ){ rawWrite( p, v ); return; }

    uint16_t fsr = getFSR( n );
    switch( kind ){
        case 1: rawWrite( (fsr + int8_t(*m_WREG)) & 0xFFF, v ); return;
        case 2: fsr = (fsr - 1) & 0xFFF; setFSR( n, fsr ); rawWrite( fsr, v ); return;
        case 3: rawWrite( fsr, v ); setFSR( n, (fsr - 1) & 0xFFF ); return;
        case 4: rawWrite( fsr, v ); setFSR( n, (fsr + 1) & 0xFFF ); return;
        default: rawWrite( fsr, v ); return;             // INDFn
    }
}

// ---------------------------------------------------------------- ALU
uint8_t Pic18Core::add( uint8_t v1, uint8_t v2, uint8_t cy )
{
    uint16_t r = uint16_t(v1) + v2 + cy;
    uint8_t res = uint8_t(r);
    int sr = int(int8_t(v1)) + int(int8_t(v2)) + cy;
    write_S_Bit( P18C,  r & 0x100 );
    write_S_Bit( P18DC, ((v1 & 0xF) + (v2 & 0xF) + cy) > 0xF );
    write_S_Bit( P18Z,  res == 0 );
    write_S_Bit( P18OV, sr > 127 || sr < -128 );
    write_S_Bit( P18N,  res & 0x80 );
    return res;
}

uint8_t Pic18Core::sub( uint8_t v1, uint8_t v2, uint8_t bw )
{
    int r = int(v1) - int(v2) - bw;
    uint8_t res = uint8_t(r);
    int sr = int(int8_t(v1)) - int(int8_t(v2)) - bw;
    write_S_Bit( P18C,  r >= 0 );                                   // C = no borrow
    write_S_Bit( P18DC, int(v1 & 0xF) - int(v2 & 0xF) - bw >= 0 );
    write_S_Bit( P18Z,  res == 0 );
    write_S_Bit( P18OV, sr > 127 || sr < -128 );
    write_S_Bit( P18N,  res & 0x80 );
    return res;
}

void Pic18Core::setZN( uint8_t v )
{
    write_S_Bit( P18Z, v == 0 );
    write_S_Bit( P18N, v & 0x80 );
}

// Write result to W (d=0) or f (d=1). phys is the already-begun access target.
// STATUS guard: flag-affecting ops with d=1,f=STATUS update flags only.
void Pic18Core::setValue( uint8_t f, uint8_t a, uint8_t d, uint8_t v, uint16_t phys )
{
    (void)f; (void)a;
    if( d == 0 ){ if( m_WREG ) *m_WREG = v; return; }
    if( phys == mapAddr(m_STATUSaddr) ) return;
    rawWrite( phys, v );
}

// ---------------------------------------------------------------- misc
void Pic18Core::saveContext()
{
    if( m_WREG_SHAD   && m_WREG )   *m_WREG_SHAD   = *m_WREG;
    if( m_STATUS_SHAD && m_STATUS ) *m_STATUS_SHAD = *m_STATUS;
    if( m_BSR_SHAD    && m_BSR )    *m_BSR_SHAD    = *m_BSR;
}

void Pic18Core::restoreContext()
{
    if( m_BSR_SHAD && m_BSR ){
        *m_BSR = *m_BSR_SHAD;
        m_bsr = *m_BSR & 0x0F;
    }
    if( m_WREG_SHAD   && m_WREG )   *m_WREG   = *m_WREG_SHAD;
    if( m_STATUS_SHAD && m_STATUS ) *m_STATUS = *m_STATUS_SHAD;
}

void Pic18Core::RETURNs( uint8_t s )
{
    if( s ) restoreContext();
    setPC( POP_STACK() );
    m_mcu->cyclesDone = 2;
}

void Pic18Core::RETFIEs( uint8_t s )
{
    if( s ) restoreContext();
    RETI();    // sets host reti flag; exitInt() restores GIE bit next step
}

void Pic18Core::SLEEPins()
{
    if( m_RCON ){ *m_RCON &= ~0x04; *m_RCON |= 0x08; }  // NOT_PD=0, NOT_TO=1
    m_mcu->sleep( true );
}

void Pic18Core::CLRWDTins()
{
    if( m_RCON ) *m_RCON |= 0x0C;                        // NOT_TO=1, NOT_PD=1
    m_mcu->wdr();
}

// ---------------------------------------------------------------- interrupts
bool Pic18Core::ipenEnabled()
{
    return m_IPENbits.reg && m_IPENbits.mask && getRegBitsBool( m_IPENbits );
}

bool Pic18Core::isHighPriority( Pic18Interrupt* iv )
{
    return !ipenEnabled() || iv->isHighIp();
}

bool Pic18Core::globalSatisfied( Pic18Interrupt* iv )
{
    bool gieh = m_GIEHbits.reg && m_GIEHbits.mask && getRegBitsBool( m_GIEHbits );
    if( !ipenEnabled() ) return gieh;
    bool giel = m_GIELbits.reg && m_GIELbits.mask && getRegBitsBool( m_GIELbits );
    return isHighPriority( iv ) ? gieh : giel;
}

void Pic18Core::enterInterrupt( bool high )
{
    if( m_INTCON ) *m_INTCON &= high ? ~0x80 : ~0x40;   // GIEH / GIEL cleared by HW
    m_mcu->interrupts()->enableGlobal( 0 );
}

void Pic18Core::exitInterrupt( bool high )
{
    if( m_INTCON ) *m_INTCON |= high ? 0x80 : 0x40;
}

void Pic18Core::updateGlobals( uint8_t )
{
    bool gieh = m_GIEHbits.reg && m_GIEHbits.mask && getRegBitsBool( m_GIEHbits );
    bool giel = m_GIELbits.reg && m_GIELbits.mask && getRegBitsBool( m_GIELbits );
    bool en = ipenEnabled() ? (gieh || giel) : gieh;
    m_mcu->interrupts()->enableGlobal( en ? 1 : 0 );

    for( Pic18Interrupt* piv : m_ints ){
        if( piv->raised() && piv->enabled() && globalSatisfied( piv ) )
            m_mcu->interrupts()->addToPending( piv );
        else
            m_mcu->interrupts()->remFromPending( piv );
    }
    updatePriorities( 0 );
}

void Pic18Core::updatePriorities( uint8_t )
{
    for( Pic18Interrupt* piv : m_ints )
        piv->setPriority( (!ipenEnabled() || piv->isHighIp()) ? 2 : 1 );
}

// ---------------------------------------------------------------- decode helpers
bool Pic18Core::isTwoWordFirst( uint16_t w )
{
    if( (w & 0xF000) == 0xC000 ) return true;                    // MOVFF
    if( (w & 0xFF00) == 0xEE00 ) return true;                    // LFSR
    if( (w & 0xFF00) == 0xEF00 ) return true;                    // GOTO
    if( (w & 0xFE00) == 0xEC00 ) return true;                    // CALL
    return false;
}

void Pic18Core::skipNext()
{
    uint16_t nw = m_progMem[m_PC];
    incDefault();
    if( isTwoWordFirst( nw ) ) incDefault();
}

// Byte-oriented operations. op codes are local to this file.
enum {
    BOP_ADDWF, BOP_ADDWFC, BOP_ANDWF, BOP_COMF, BOP_DECF, BOP_IORWF,
    BOP_MOVF, BOP_RLCF, BOP_RLNCF, BOP_RRCF, BOP_RRNCF, BOP_SUBFWB,
    BOP_SUBWF, BOP_SUBWFB, BOP_SWAPF, BOP_XORWF, BOP_INCF,
    BOP_DECFSZ, BOP_DCFSNZ, BOP_INCFSZ, BOP_INFSNZ,
    BOP_CLRF, BOP_SETF, BOP_NEGF, BOP_MOVWF, BOP_MULWF,
    BOP_CPFSEQ, BOP_CPFSGT, BOP_CPFSLT, BOP_TSTFSZ
};

void Pic18Core::doByteOp( uint8_t op, uint8_t f, uint8_t d, uint8_t a )
{
    uint16_t phys = beginAccess( f, a );
    uint8_t old = rawRead( phys );
    uint8_t w = m_WREG ? *m_WREG : 0;
    uint8_t nv = old;
    bool toF = d != 0;
    bool skip = false;
    bool writeBack = true;

    switch( op ){
        case BOP_ADDWF:  nv = add( old, w, 0 ); break;
        case BOP_ADDWFC: nv = add( old, w, (*m_STATUS & (1<<P18C)) ? 1 : 0 ); break;
        case BOP_ANDWF:  nv = old & w; setZN( nv ); break;
        case BOP_COMF:   nv = old ^ 0xFF; setZN( nv ); break;
        case BOP_DECF:   nv = sub( old, 1, 0 ); break;
        case BOP_INCF:   nv = add( old, 1, 0 ); break;
        case BOP_IORWF:  nv = old | w; setZN( nv ); break;
        case BOP_MOVF:   nv = old; setZN( nv ); break;
        case BOP_RLCF: { uint8_t c = (*m_STATUS >> P18C) & 1;
                         nv = uint8_t(old << 1) | c;
                         write_S_Bit( P18C, old & 0x80 ); setZN( nv ); break; }
        case BOP_RLNCF:  nv = uint8_t(old << 1); setZN( nv ); break;
        case BOP_RRCF: { uint8_t c = (*m_STATUS >> P18C) & 1;
                         write_S_Bit( P18C, old & 0x01 );
                         nv = uint8_t(old >> 1) | (c << 7); setZN( nv ); break; }
        case BOP_RRNCF:  nv = old >> 1; setZN( nv ); break;
        case BOP_SUBFWB: nv = sub( w, old, (*m_STATUS & (1<<P18C)) ? 0 : 1 ); break;
        case BOP_SUBWF:  nv = sub( old, w, 0 ); break;
        case BOP_SUBWFB: nv = sub( old, w, (*m_STATUS & (1<<P18C)) ? 0 : 1 ); break;
        case BOP_SWAPF:  nv = uint8_t((old << 4) | (old >> 4)); break;
        case BOP_XORWF:  nv = old ^ w; setZN( nv ); break;
        case BOP_DECFSZ: nv = old - 1; skip = (nv == 0); break;
        case BOP_DCFSNZ: nv = old - 1; skip = (nv != 0); break;
        case BOP_INCFSZ: nv = old + 1; skip = (nv == 0); break;
        case BOP_INFSNZ: nv = old + 1; skip = (nv != 0); break;
        case BOP_CLRF:   nv = 0; toF = true; write_S_Bit( P18Z, true ); break;
        case BOP_SETF:   nv = 0xFF; toF = true; break;
        case BOP_NEGF:   nv = sub( 0, old, 0 ); toF = true; break;
        case BOP_MOVWF:  nv = w; toF = true; break;
        case BOP_MULWF: { uint16_t p = uint16_t(w) * old;
                          if( m_PRODL ) *m_PRODL =  p       & 0xFF;
                          if( m_PRODH ) *m_PRODH = (p >> 8) & 0xFF;
                          writeBack = false; break; }
        case BOP_CPFSEQ: skip = (old == w); writeBack = false; break;
        case BOP_CPFSGT: skip = (old >  w); writeBack = false; break;
        case BOP_CPFSLT: skip = (old <  w); writeBack = false; break;
        case BOP_TSTFSZ: skip = (old == 0); writeBack = false; break;
        default: writeBack = false; break;
    }

    if( writeBack ) setValue( f, a, toF ? 1 : 0, nv, phys );
    endAccess();
    if( skip ) skipNext();
}

void Pic18Core::runStep()
{
    if( m_PC >= m_progSize ) m_PC = 0;               // wrap safety
    uint16_t instr = m_progMem[m_PC] & 0xFFFF;

    m_mcu->cyclesDone = 0;
    incDefault();
    m_RET_ADDR = m_PC;

    decode( instr );
}

void Pic18Core::decode( uint16_t w )
{
    // Standalone second words (1111 xxxx...) execute as NOP.
    if( (w & 0xF000) == 0xF000 ) return;

    uint8_t f = uint8_t(w & 0xFF);

    // ---- MOVFF (1100) ----
    if( (w & 0xF000) == 0xC000 ){
        uint16_t src = w & 0x0FFF;
        uint16_t w2 = fetchSecondWord();
        uint16_t dst = w2 & 0x0FFF;
        SET_RAM( dst, GET_RAM( src ) );
        return;
    }

    // ---- BRA / RCALL (1101 0/1) ----
    if( (w & 0xF000) == 0xD000 ){
        int offset = int16_t((w & 0x7FF) << 5) >> 5;
        if( w & 0x0800 ){                            // RCALL
            PUSH_STACK( m_PC );
            setPC( m_PC + offset );
            m_mcu->cyclesDone = 2;
        }else{                                       // BRA: 1 cycle
            setPC( m_PC + offset );
        }
        return;
    }

    // ---- E000 major: conditional branches, CALL, LFSR, GOTO ----
    if( (w & 0xF000) == 0xE000 ){
        if( (w & 0xFF00) == 0xEF00 ){                // GOTO
            uint16_t w2 = fetchSecondWord();
            uint32_t byteAddr = ((uint32_t(w2 & 0x0FFF) << 8) | (w & 0xFF)) << 1;
            setPC( byteAddr >> 1 );
            m_mcu->cyclesDone = 2;
            return;
        }
        if( (w & 0xFE00) == 0xEC00 ){                // CALL s
            uint16_t w2 = fetchSecondWord();
            uint32_t byteAddr = ((uint32_t(w2 & 0x0FFF) << 8) | (w & 0xFF)) << 1;
            PUSH_STACK( m_PC );
            if( w & 0x0100 ) saveContext();          // s=1 FAST
            setPC( byteAddr >> 1 );
            m_mcu->cyclesDone = 2;
            return;
        }
        if( (w & 0xFF00) == 0xEE00 ){                // LFSR fn, k
            uint16_t w2 = fetchSecondWord();
            int fn = (w >> 4) & 0x03;
            uint16_t k = ((w & 0x0F) << 8) | (w2 & 0xFF);
            if( fn < 3 ) setFSR( fn, k );
            return;
        }
        // Conditional branches E0xx..E7xx
        int code = (w >> 8) & 0x07;
        bool take = false;
        switch( code ){
            case 0: take = (*m_STATUS >> P18Z)  & 1; break;   // BZ
            case 1: take = !((*m_STATUS >> P18Z)  & 1); break;// BNZ
            case 2: take = (*m_STATUS >> P18C)  & 1; break;   // BC
            case 3: take = !((*m_STATUS >> P18C)  & 1); break;// BNC
            case 4: take = (*m_STATUS >> P18OV) & 1; break;   // BOV
            case 5: take = !((*m_STATUS >> P18OV) & 1); break;// BNOV
            case 6: take = (*m_STATUS >> P18N)  & 1; break;   // BN
            case 7: take = !((*m_STATUS >> P18N)  & 1); break;// BNN
        }
        if( take ){
            int offset = int8_t(w & 0xFF);
            setPC( m_PC + offset );
            m_mcu->cyclesDone = 2;
        }
        return;
    }

    // ---- Bit-oriented: BSF 8, BCF 9, BTFSS A, BTFSC B, BTG 7 ----
    uint8_t major4 = (w >> 12) & 0x0F;
    if( major4 == 0x8 || major4 == 0x9 || major4 == 0xA || major4 == 0xB || major4 == 0x7 ){
        uint8_t b = (w >> 9) & 0x07;
        uint8_t a = (w >> 8) & 0x01;
        uint16_t phys = beginAccess( f, a );
        uint8_t old = rawRead( phys );
        bool skip = false;
        switch( major4 ){
            case 0x8: rawWrite( phys, old |  (1<<b) ); break;             // BSF
            case 0x9: rawWrite( phys, old & ~(1<<b) ); break;             // BCF
            case 0x7: rawWrite( phys, old ^  (1<<b) ); break;             // BTG
            case 0xA: skip = (old & (1<<b)) != 0; break;                  // BTFSS
            case 0xB: skip = (old & (1<<b)) == 0; break;                  // BTFSC
        }
        endAccess();
        if( skip ) skipNext();
        return;
    }

    // ---- 0000 major: misc + literal + MULWF/DECF ----
    if( major4 == 0x0 ){
        // Exact misc encodings first (they overlap MULWF f<0x10 space).
        switch( w ){
            case 0x0000: return;                                     // NOP
            case 0x0003: SLEEPins();   return;
            case 0x0004: CLRWDTins();  return;
            case 0x0005: PUSH_STACK( m_PC ); return;                 // PUSH
            case 0x0006: (void)POP_STACK(); return;                  // POP
            case 0x0007: {                                           // DAW
                uint8_t v = *m_WREG;
                uint8_t adj = 0;
                if( (*m_STATUS & (1<<P18DC)) || (v & 0x0F) > 9 ) adj += 0x06;
                if( (*m_STATUS & (1<<P18C))  || (v >> 4)     > 9 ) adj += 0x60;
                uint16_t r = uint16_t(v) + adj;
                *m_WREG = uint8_t(r);
                write_S_Bit( P18C, adj != 0 );
                (void)r;
                return; }
            case 0x0010: RETFIEs(0); return;
            case 0x0011: RETFIEs(1); return;
            case 0x0012: RETURNs(0); return;
            case 0x0013: RETURNs(1); return;
            case 0x00FF: reset(); return;                            // RESET
            default: break;
        }
        if( w >= 0x0008 && w <= 0x000B ){                            // TBLRD
            uint32_t ptr = tblPtr();
            int mode = w & 0x03;
            if( mode == 3 ) ptr++;
            uint16_t word = (ptr >> 1) < m_progSize ? m_progMem[ptr >> 1] : 0xFFFF;
            if( m_TABLAT ) *m_TABLAT = (ptr & 1) ? uint8_t(word >> 8) : uint8_t(word);
            if( mode == 1 ) ptr++; else if( mode == 2 ) ptr--;
            setTblPtr( ptr );
            m_mcu->cyclesDone = 2;
            return;
        }
        if( w >= 0x000C && w <= 0x000F ){                            // TBLWT
            uint32_t ptr = tblPtr();
            int mode = w & 0x03;
            if( mode == 3 ) ptr++;
            uint32_t wi = ptr >> 1;
            if( wi < m_progSize && m_TABLAT ){
                if( ptr & 1 ) m_progMem[wi] = (m_progMem[wi] & 0x00FF) | (uint16_t(*m_TABLAT) << 8);
                else          m_progMem[wi] = (m_progMem[wi] & 0xFF00) | *m_TABLAT;
            }
            if( mode == 1 ) ptr++; else if( mode == 2 ) ptr--;
            setTblPtr( ptr );
            m_mcu->cyclesDone = 2;
            return;
        }
        if( (w & 0xFFF0) == 0x0100 ){                                // MOVLB
            uint8_t k = w & 0x0F;
            if( m_BSR ) *m_BSR = k;
            m_bsr = k;
            return;
        }
        uint8_t hi = (w >> 8) & 0x0F;
        if( hi >= 8 ){                                               // Literal ops
            uint8_t k = uint8_t(w & 0xFF);
            switch( hi ){
                case 0x8: *m_WREG = sub( k, *m_WREG, 0 ); break;             // SUBLW
                case 0x9: *m_WREG |= k; setZN( *m_WREG ); break;             // IORLW
                case 0xA: *m_WREG ^= k; setZN( *m_WREG ); break;             // XORLW
                case 0xB: *m_WREG &= k; setZN( *m_WREG ); break;             // ANDLW
                case 0xC: *m_WREG = k; RETURNs(0); break;                    // RETLW
                case 0xD: { uint16_t p = uint16_t(k) * *m_WREG;              // MULLW
                            if( m_PRODL ) *m_PRODL =  p       & 0xFF;
                            if( m_PRODH ) *m_PRODH = (p >> 8) & 0xFF;
                            break; }
                case 0xE: *m_WREG = k; break;                                // MOVLW
                case 0xF: *m_WREG = add( k, *m_WREG, 0 ); break;             // ADDLW
            }
            return;
        }
        if( ((w >> 10) & 0x3F) == 0x00 && (w & 0x0200) ){           // MULWF (0000 001a)
            doByteOp( BOP_MULWF, f, 1, (w >> 8) & 1 );
            return;
        }
        if( ((w >> 10) & 0x3F) == 0x01 ){                           // DECF (0000 01da)
            doByteOp( BOP_DECF, f, (w >> 9) & 1, (w >> 8) & 1 );
            return;
        }
        return; // unknown 0x02xx/0x04xx-07xx in XINST-off space: NOP
    }

    // ---- Byte-oriented majors 1..6 ----
    uint8_t d = (w >> 9) & 0x01;
    uint8_t a = (w >> 8) & 0x01;
    uint8_t sub2 = (w >> 10) & 0x03;

    if( major4 == 0x6 ){                                            // 0110: bits11-9 sub-op
        uint8_t sop = (w >> 9) & 0x07;
        switch( sop ){
            case 0: doByteOp( BOP_CPFSLT, f, 0, a ); return;
            case 1: doByteOp( BOP_CPFSEQ, f, 0, a ); return;
            case 2: doByteOp( BOP_CPFSGT, f, 0, a ); return;
            case 3: doByteOp( BOP_TSTFSZ, f, 0, a ); return;
            case 4: doByteOp( BOP_SETF,   f, 0, a ); return;
            case 5: doByteOp( BOP_CLRF,   f, 0, a ); return;
            case 6: doByteOp( BOP_NEGF,   f, 0, a ); return;
            case 7: doByteOp( BOP_MOVWF,  f, 0, a ); return;
        }
        return;
    }

    switch( major4 ){
        case 0x1:
            switch( sub2 ){
                case 0: doByteOp( BOP_IORWF, f, d, a ); break;
                case 1: doByteOp( BOP_ANDWF, f, d, a ); break;
                case 2: doByteOp( BOP_XORWF, f, d, a ); break;
                case 3: doByteOp( BOP_COMF,  f, d, a ); break;
            } return;
        case 0x2:
            switch( sub2 ){
                case 0: doByteOp( BOP_ADDWFC, f, d, a ); break;
                case 1: doByteOp( BOP_ADDWF,  f, d, a ); break;
                case 2: doByteOp( BOP_INCF,   f, d, a ); break;
                case 3: doByteOp( BOP_DECFSZ, f, d, a ); break;
            } return;
        case 0x3:
            switch( sub2 ){
                case 0: doByteOp( BOP_RRCF,  f, d, a ); break;
                case 1: doByteOp( BOP_RLCF,  f, d, a ); break;
                case 2: doByteOp( BOP_SWAPF, f, d, a ); break;
                case 3: doByteOp( BOP_INCFSZ, f, d, a ); break;
            } return;
        case 0x4:
            switch( sub2 ){
                case 0: doByteOp( BOP_RRNCF,  f, d, a ); break;
                case 1: doByteOp( BOP_RLNCF,  f, d, a ); break;
                case 2: doByteOp( BOP_INFSNZ, f, d, a ); break;
                case 3: doByteOp( BOP_DCFSNZ, f, d, a ); break;
            } return;
        case 0x5:
            switch( sub2 ){
                case 0: doByteOp( BOP_MOVF,   f, d, a ); break;
                case 1: doByteOp( BOP_SUBFWB, f, d, a ); break;
                case 2: doByteOp( BOP_SUBWFB, f, d, a ); break;
                case 3: doByteOp( BOP_SUBWF,  f, d, a ); break;
            } return;
        default:
            return; // unknown: NOP
    }
}

uint32_t Pic18Core::tblPtr()
{
    uint32_t u = m_TBLPTRU ? (*m_TBLPTRU & 0x1F) : 0;
    uint32_t h = m_TBLPTRH ? *m_TBLPTRH : 0;
    uint32_t l = m_TBLPTRL ? *m_TBLPTRL : 0;
    return (u << 16) | (h << 8) | l;
}

void Pic18Core::setTblPtr( uint32_t ptr )
{
    ptr &= 0x1FFFFF;
    if( m_TBLPTRL ) *m_TBLPTRL =  ptr        & 0xFF;
    if( m_TBLPTRH ) *m_TBLPTRH = (ptr >>  8) & 0xFF;
    if( m_TBLPTRU ) *m_TBLPTRU = (ptr >> 16) & 0x1F;
}

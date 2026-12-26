/***************************************************************************
 *   Copyright (C) 2016 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "component.h"
#include "e-element.h"
#include "pin.h"

class Hd44780_Base : public Component
{
    public:
        Hd44780_Base( QString type, QString id );
        ~Hd44780_Base();

        int cols() { return m_cols; }
        void setCols( int cols );
        
        int rows() { return m_rows; }
        void setRows( int rows );

        bool strictBusy() { return m_strictBusy; }
        void setStrictBusy( bool s ) { m_strictBusy = s; }

        void init();

        void showPins( bool show );
        
        virtual void paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w );
        
    protected:
        void clearDDRAM();
        void clearLcd();
        void writeData( int data );
        void proccessCommand( int command );
        void functionSet( int data );
        void C_D_Shift( int data );
        void dispControl( int data );
        void entryMode( int data );
        void cursorHome();
        void setDDaddr( int addr );
        void setCGaddr( int addr );

        bool isBusy();
        void setBusy( uint64_t time );
        bool checkBusy(); // Call it when an instruction is received, returns false if it must be ignored
        
        QImage m_fontImg;          //Characters image

        int m_DDram[80];           //80 DDRAM
        int m_CGram[64];           //64 CGRAM
        
        int m_rows;
        int m_cols;
        int m_imgWidth;
        int m_imgHeight;
        
        int m_cursPos;
        int m_shiftPos;
        int m_direction;
        int m_shiftDisp;
        int m_dispOn;
        int m_cursorOn;
        int m_cursorBlink;
        int m_dataLength;
        //int m_dispLines;
        int m_lineLength;
        int m_DDaddr;
        int m_CGaddr;
        int m_nibble;
        int m_input;
        
        bool m_lastClock;
        bool m_writeDDRAM;
        bool m_blinking;

        uint64_t m_lastCircTime;

        // Execution times in ps
        uint64_t m_clearTime;   // Clear display and Cursor home
        uint64_t m_commandTime; // Other commands
        uint64_t m_dataTime;    // Read or write data

        uint64_t m_busyEnd;     // Simulation time (ps) when last instruction finishes
        bool m_busyWarned;      // Early instruction already reported in this run
        bool m_startWarned;     // Instruction before power on time already reported in this run
        bool m_strictBusy;      // Ignore instructions received while busy, like real hardware

        //Inputs
        Pin* m_pinRS;
        Pin* m_pinRW;
        Pin* m_pinEn;
        std::vector<Pin*> m_dataPin;
};

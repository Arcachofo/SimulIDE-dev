/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "serialmon.h"
#include "transmodule.h"
#include "simulator.h"
#include "utils.h"

SerialMonitor::SerialMonitor( QWidget* parent, TransModule* module )
             : QDialog( parent )
             , Updatable()
             , m_uartInPanel(this)
             , m_uartOutPanel(this)
{
    setupUi(this);

    setWindowFlags( Qt::Window | Qt::WindowTitleHint | Qt::Tool | Qt::WindowSystemMenuHint
                   | Qt::WindowCloseButtonHint );

    m_uartInPanel.setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Expanding );
    m_uartOutPanel.setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Expanding );
    m_uartInPanel.setReadOnly( true );
    m_uartOutPanel.setReadOnly( true );
    panelLayout->addWidget( &m_uartInPanel );
    panelLayout->addWidget( &m_uartOutPanel );

    m_module = module;
    m_printMode = 0;
    m_paused = false;

    Simulator::self()->addToUpdateList( this );
}

void SerialMonitor::updateStep()
{
    if( isVisible() && !m_paused ){
        m_uartInPanel.updateStep();
        m_uartOutPanel.updateStep();
    }
}

void SerialMonitor::on_pauseButton_clicked()
{
    m_paused = pauseButton->isChecked();
    if( m_paused ) pauseButton->setText( tr("Resume") );
    else           pauseButton->setText( tr("Pause") );
}

void SerialMonitor::on_printBox_currentIndexChanged( int index )
{
    m_printMode = index;
}

void SerialMonitor::printIn( int value ) // Receive one byte on Uart
{
    if( m_paused ) return;
    m_uartInPanel.appendText( valToString( value ) );
}

void SerialMonitor::printOut( int value ) // Send value to OutPanelText
{
    if( m_paused ) return;
    m_uartOutPanel.appendText( valToString( value ) );
}

QString SerialMonitor::valToString( int val )
{
    uint8_t byte = val & 0xFF;

    QString text = "";

    switch( m_printMode )
    {
        case 0: text.append( QChar(byte) );          break; // ASCII
        case 1: text = decToBase( byte, 16, 2 )+" "; break; // HEX
        case 2: text = decToBase( byte, 10, 3 )+" "; break; // DEC
        case 3: text = decToBase( byte,  8, 3 )+" "; break; // OCT
        case 4: text = decToBase( byte,  2, 8 )+" ";        // BIN
    }
    return text;
}

void SerialMonitor::closeEvent( QCloseEvent* event )
{
    event->accept();
    m_module->monitorClosed();
}

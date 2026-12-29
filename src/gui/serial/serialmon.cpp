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

    printBox->addItem( tr("ASCII"), "ASCII" ); // Translated label, id
    printBox->addItem( tr("HEX")  , "HEX" );
    printBox->addItem( tr("DEC")  , "DEC" );
    printBox->addItem( tr("OCT")  , "OCT" );
    printBox->addItem( tr("BIN")  , "BIN" );

    m_module = module;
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

    QString mode = printBox->currentData().toString();
    QString text = "";

    if     ( mode == "ASCII" ) text.append( QChar(byte) );
    else if( mode == "HEX"   ) text = decToBase( byte, 16, 2 )+" ";
    else if( mode == "DEC"   ) text = decToBase( byte, 10, 3 )+" ";
    else if( mode == "OCT"   ) text = decToBase( byte,  8, 3 )+" ";
    else if( mode == "BIN"   ) text = decToBase( byte,  2, 8 )+" ";

    return text;
}

void SerialMonitor::closeEvent( QCloseEvent* event )
{
    event->accept();
    m_module->monitorClosed();
}

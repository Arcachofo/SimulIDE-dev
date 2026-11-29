/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "voltsource.h"
#include "itemlibrary.h"
#include "propdialog.h"
#include "simulator.h"
#include "custombutton.h"
#include "iopin.h"

#include "doubleprop.h"

#define tr(str) simulideTr("VoltSource",str)

Component* VoltSource::construct( QString type, QString id )
{ return new VoltSource( type, id ); }

LibraryItem* VoltSource::libraryItem()
{
    return new LibraryItem(
        tr("Voltage Source"),
        "Sources",
        "voltsource.png",
        "Voltage Source",
        VoltSource::construct );
}

VoltSource::VoltSource( QString type, QString id )
          : VarSource( type, id )
{
    m_pin.resize(1);
    m_pin[0] = m_outPin = new IoPin( 0, QPoint(28,16), id+"-outPin", 0, this, source );

    m_outPin->setOutHighV( 0 );
    m_outPin->setOutLowV( 0 );

    m_unit = "V";
    addPropGroup( { tr("Main"), {
        new DoubProp<VoltSource>("Value_Volt", tr("Current Value"), "V"
                                , this, &VoltSource::getVal, &VoltSource::setVal ),

        new DoubProp<VoltSource>("MaxValue", tr("Max. Voltage"), "V"
                                , this, &VoltSource::maxValue, &VoltSource::setMaxValue ),

        new DoubProp<VoltSource>("MinValue", tr("Min. Voltage"), "V"
                                , this, &VoltSource::minValue, &VoltSource::setMinValue )
    }, 0} );

    setShowProp("MaxValue");
    setPropStr( "MaxValue", "5 V" );
    dialChanged( 0 );
}
VoltSource::~VoltSource() {}

void VoltSource::updateStep()
{
    if( m_changed ) 
    {
        m_outPin->setOutHighV( m_outValue );
        m_outPin->setOutState( m_button->isChecked() );
        if( m_propDialog ) m_propDialog->updtValues();
        m_changed = false;
}   }

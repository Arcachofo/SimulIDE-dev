/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QComboBox>

#include "propval.h"
#include "propdialog.h"
#include "comproperty.h"
#include "circuit.h"
#include "simulator.h"

PropVal::PropVal( PropDialog* parent, CompBase* comp, ComProperty* prop )
       : QWidget( parent )
{
    m_propDialog = parent;
    m_component = comp;
    m_property  = prop;
    m_propName  = prop->name();
    m_blocked = false;
}
PropVal::~PropVal() {}

void PropVal::addDividers( QComboBox* unitBox, QString unit )
{
    unitBox->addItem("p"+unit );
    unitBox->addItem("n"+unit );
    unitBox->addItem("µ"+unit );
    unitBox->addItem("m"+unit );
}

void PropVal::addMultipliers( QComboBox* unitBox, QString unit )
{
    unitBox->addItem(    unit );
    unitBox->addItem("k"+unit );
    unitBox->addItem("M"+unit );
    unitBox->addItem("G"+unit );
    unitBox->addItem("T"+unit );
}

void PropVal::setValStr( QString val )
{
    Simulator::self()->waitThread(); // Setters can change the circuit
    m_property->setValStr( val );
}

void PropVal::prepareChange()
{
    m_undo = m_property->flags() & propNoCopy;
    if( !m_undo ) return;
    m_oldValue = m_property->getValStr();
    Circuit::self()->deleteNewConnector();
    Circuit::self()->beginUndoStep();
}

void PropVal::saveChanges()
{
    if( m_undo ){ // Don'use endUndoStep() because We need addCompChange() before endCircuitBatch()
        Circuit::self()->calcCircuitChanges();
        Circuit::self()->addCompChange( m_component->getUid(), m_propName, m_oldValue );
        Circuit::self()->endCircuitBatch();
    }
    else m_propDialog->changed();
    m_propDialog->updtValues();
}

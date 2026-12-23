/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "compbase.h"
#include "circuit.h"
#include "propdialog.h"
#include "comproperty.h"
#include "simulator.h"

CompBase::CompBase( QString type, QString id )
{
    m_id   = id;
    m_type = type;

    m_propDialog = nullptr;
}
CompBase::~CompBase()
{
    for( ComProperty* p : m_propMap.values() ) delete p;
    if( m_propDialog )
    {
        m_propDialog->setParent( nullptr );
        m_propDialog->close();
        m_propDialog->deleteLater();
    }
}

void CompBase::loadProperties( QVector<propStr_t> properties ) // Set properties in correct order
{
    for( propStr_t prop : properties ) // Set properties
        setPropStr( prop.name, prop.value );
}

void CompBase::remPropGroup( QString name )
{
    for( int i=0; i<m_propGroups.size(); ++i )
    {
        if( m_propGroups.at(i).name == name )
        {
            for( ComProperty* p : m_propGroups.at(i).propList ) // Removed properties: delete them
            {
                if( m_propMap.value( p->name() ) == p ) m_propMap.remove( p->name() );
                delete p;
            }
            m_propGroups.removeAt(i);
            break;
}   }   }

void CompBase::addPropGroup( propGroup pg, bool list )
{
    m_propGroups.append( pg );

    if( list )
        for( ComProperty* p : pg.propList ) m_propMap[p->name()] = p;
}

void CompBase::appendPropGroup( QString group, QList<ComProperty*> props, bool list )
{
    propGroup* pg = getPropGroup( group );
    if( !pg ) return;

    for( int i=0; i<props.size(); ++i )
    {
        ComProperty* p = props.at(i);
        pg->propList.append( p );
        if( list ) m_propMap[p->name()] = p;
    }
}

propGroup* CompBase::getPropGroup( QString name )
{
    for( int i=0; i<m_propGroups.size(); ++i )
    {
        propGroup& pg = m_propGroups[i];
        if( pg.name == name ) return &pg;
    }
    return nullptr;
}

void CompBase::addProperty( QString group, ComProperty* p, bool list )
{
    propGroup* pg = getPropGroup( group );
    if( !pg ) return;
    pg->propList.append( p );
    if( list ) m_propMap[p->name()] = p;
}

void CompBase::remProperty( QString prop )
{
    for( int i=0; i<m_propGroups.size(); ++i )
    {
        propGroup pg = m_propGroups.at(i);
        for( ComProperty* p : pg.propList )
        {
            if( p->name() != prop ) continue;
            pg.propList.removeAll( p );
            m_propGroups.replace( i, pg );
            m_propMap.remove( prop );
            delete p;
            return;
}   }   }

bool CompBase::setPropStr( QString prop, QString val )
{
    ComProperty* p = m_propMap.value( prop );
    if( !p ) return propNotFound( prop, val );

    if( Simulator::self() ) Simulator::self()->waitThread(); // Setters can change the circuit
    p->setValStr( val );
    if( m_propDialog ) m_propDialog->updtValues();

    return true;
}
QString CompBase::getPropStr( QString prop )
{
    ComProperty* p = m_propMap.value( prop );
    if( p ) return p->getValStr();
    return "";
}

QString CompBase::toString() // Used to save circuit
{
    QString item = "\n<item ";
    for( propGroup pg : m_propGroups )
    {
        if( !Circuit::self()->getBoard() )     // Not a Subcircit Board
        {
            if( pg.name == "Board") continue;  // Don't save Board properties
        }

        for( ComProperty* prop : pg.propList )
        {
            if( prop->flags() & propNoSave ) continue; // Not a setting: value only useful at runtime

            QString val = prop->toString();
            if( val.isEmpty() ) continue;
            item += prop->name() + "=\""+val+"\" ";
    }   }
    item += "/>\n";

    return item;
}

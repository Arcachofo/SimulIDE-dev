/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QGuiApplication>
#include <QCursor>

#include "linker.h"
#include "component.h"
#include "circuit.h"

Linker* Linker::m_selecComp = nullptr;

Linker::Linker()
      : m_linkCursor( QPixmap(":/link.png"), 10, 10 )
{}
Linker::~Linker()
{
    if( m_selecComp == this ){                                 // Cancel link to components
        Linker::compSelected( nullptr );
        QGuiApplication::restoreOverrideCursor();
    }
    for( Component* comp : m_linkedComp ) comp->setLinkedTo( nullptr );
}

QString Linker::getLinks()
{
    QString links;

    for( Component* comp : m_linkedComp ) links.append( comp->getUid()+"," );

    return links;
}

void Linker::setLinks( QString links )
{
    m_linkedStr = links;
}

void Linker::createLinks( QList<Component*>* compList )
{
    QStringList components = m_linkedStr.split(",");
    for( QString uid : components )
    {
        if( uid.isEmpty() ) continue;

        Component* linked = nullptr;
        for( Component* comp : *compList )
        {
            if( comp->getUid() == uid ){ linked = comp; break; }
            if( !linked && comp->getUid().contains( uid ) ) linked = comp;
        }
        if( linked && linked->setLinkedTo( this ) ) m_linkedComp.append( linked );
    }
}

void Linker::restoreLinks( QList<Component*>* compList ) // Undo/Redo: replace links with the ones in m_linkedStr
{
    for( Component* comp : m_linkedComp ) comp->setLinkedTo( nullptr );
    m_linkedComp.clear();
    createLinks( compList );
}

void Linker::startLinking()  // Start linking Components
{
    stopLinking();
    m_selecComp = this;

    showLinked( true );

    QGuiApplication::setOverrideCursor( m_linkCursor ); // ( Qt::PointingHandCursor );
}

void Linker::stopLinking() // Static
{
     if( !m_selecComp ) return;
     m_selecComp->compSelected( nullptr );

     QGuiApplication::restoreOverrideCursor();
}

void Linker::compSelected( Component* comp )
{
    if( comp )  // One Component was selected to link
    {
        bool linked = m_linkedComp.contains( comp );

        if( linked )
        {
            comp->setLinkedTo( nullptr );
            comp->m_linkNumber = -1;
            m_linkedComp.removeAll( comp );
        }else{
            if( comp->setLinkedTo( this ) ) m_linkedComp.append( comp );
        }
        showLinked( true );
    }
    else       // End of linking Components
    {
        m_selecComp = nullptr;
        showLinked( false );
    }

    if( m_linkedComp.size() ) Circuit::self()->addLinkerComp( dynamic_cast<Component*>(this) );
    else                      Circuit::self()->remLinkerComp( dynamic_cast<Component*>(this) );
}

void Linker::showLinked( bool show )
{
    if( show ){
        for( int i=0; i<m_linkedComp.size(); ++i ) // Set numbers for visualization
        {
            Component* comp = m_linkedComp.at( i );
            comp->m_linkNumber = i;
            comp->update();
        }
    }else{
        for( Component* comp : m_linkedComp )  // Clear numbers for visualization
            comp->m_linkNumber = -1;
    }
    Circuit::self()->update();
}

void Linker::emitLinkedValue( double v, int i )
{
    for( Component* comp : m_linkedComp ) comp->setLinkedValue( v, i );
}


/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QSet>
#include <QCursor>

class Component;

class MAINMODULE_EXPORT Linker
{
    friend class Circuit;

    public:
        Linker();
        ~Linker();

        QString getLinks();
        void setLinks( QString links );

        void removeLinked( Component* comp ) { m_linkedComp.removeOne( comp ); }

        Component* getLinkedComp( int i ) { return m_linkedComp.value( i ); }
        void emitLinkedValue( double v, int i=0 );

        bool hasLinks() { return !m_linkedStr.isEmpty(); }

        void startLinking();
 static void stopLinking();

 static Linker* m_selecComp;

        virtual void createLinks( QList<Component*>* );
        void restoreLinks( QList<Component*>* compList );
        virtual void compSelected( Component* comp );

        void showLinked( bool show );

    protected:
        QList<Component*> m_linkedComp;

        QString m_linkedStr;

        QCursor m_linkCursor;
};

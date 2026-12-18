/***************************************************************************
 *   Copyright (C) 2016 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "push_base.h"

class LibraryItem;

class Push : public PushBase
{
    public:
        Push( QString type, QString id );
        ~Push();

        void stamp() override;

        void  SetupSwitches( int poles, int throws ) override;

        void setPoles( int poles ) override;
        void setDt( bool dt ) override;

        QString variant() { return m_smd ? "SMD" : "Normal"; }
        void setVariant( QString v );

        void setHidden( bool hid, bool hidArea=false, bool hidLabel=false ) override;

 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

        void paint( QPainter* p, const QStyleOptionGraphicsItem* option, QWidget* widget ) override;

    private:
        void updateGeometry();
        void paintSmd( QPainter* p );

        bool m_smd;
        bool m_hidArea;
};

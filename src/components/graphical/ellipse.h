/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "shape.h"

class LibraryItem;

class Ellipse : public Shape
{
    public:
        Ellipse( QString type, QString id );
        ~Ellipse();
        
 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

        QPainterPath shape() const override;
        void paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w ) override;
};

/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "gate.h"
#include "component.h"

class LibraryItem;

class AndGate : public Gate
{
    public:
        AndGate( QString type, QString id );
        ~AndGate();
        
 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

    protected:
        void updatePath() override;
};

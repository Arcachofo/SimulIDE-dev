/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "diode.h"

class LibraryItem;

class Zener : public Diode
{
    public:
        Zener( QString type, QString id );
        ~Zener();

 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();
};

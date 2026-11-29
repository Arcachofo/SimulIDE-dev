/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "varsource.h"

class LibraryItem;
class IoPin;

class VoltSource : public VarSource
{
    public:
        VoltSource( QString type, QString id );
        ~VoltSource();

 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

        void updateStep() override;

    private:
        IoPin* m_outPin;
};

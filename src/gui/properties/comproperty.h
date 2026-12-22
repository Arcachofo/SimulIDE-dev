/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>

enum propFlags{
    propHidden = 1,
    propNoCopy = 1<<1,
    propNoSave = 1<<2
};

class MAINMODULE_EXPORT ComProperty
{
    public:
        ComProperty( QString name, QString caption, QString unit, QString type, uint8_t flags );
        virtual ~ComProperty(){;}

        QString name();
        QString capt();
        QString type();
        QString unit();
        uint8_t flags();

        virtual void    setValStr( QString );
        virtual QString getValStr();
        virtual double  getValue();

        virtual QString toString();

    protected:
        QString m_name;
        QString m_capt;
        QString m_type;
        QString m_unit;
        uint8_t m_flags;
};

/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "ui_enumval.h"
#include "propval.h"

class Component;
class PropDialog;

class EnumVal : public PropVal, private Ui::EnumVal
{
    Q_OBJECT
    
    public:
        EnumVal( PropDialog* parent, CompBase* comp, ComProperty* prop );
        ~EnumVal();

        virtual void setup( bool isComp ) override;
        virtual void updtValues() override;

        void setEnums( QString e );

    public slots:
        void on_showVal_toggled( bool checked );
        void on_valueBox_currentIndexChanged( int index );

    protected:
        QStringList m_enums;
};

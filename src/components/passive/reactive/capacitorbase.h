/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "reactive.h"

class CapacitorBase : public Reactive
{
    public:
        CapacitorBase( QString type, QString id );
        ~CapacitorBase();

        void updateStep() override;

        void setCurrentValue( double c ) override;

    protected:
        double updtRes()  override { return m_tStep/m_capacitance; }
        double updtCurr() override { return m_volt*m_admit; }
        void stepChanged() override { updtReactStep(); m_curSource = updtCurr(); } // Current source must match new admitance

        double m_capacitance;
};

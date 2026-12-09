/***************************************************************************
 *   Copyright (C) 2017 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QObject>

class AppIface
{
    public:
        virtual ~AppIface() {}
        virtual void initialize() = 0;
        virtual void terminate() = 0;
};

QT_BEGIN_NAMESPACE
Q_DECLARE_INTERFACE( AppIface, "com.SimulIDE.Plugin.AppIface/1.0" );
QT_END_NAMESPACE

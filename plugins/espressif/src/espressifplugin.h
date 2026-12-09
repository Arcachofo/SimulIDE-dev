/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QObject>

#include "appiface.h"

class EspressifPlugin : public QObject, public AppIface
{
    Q_OBJECT
    Q_PLUGIN_METADATA( IID "com.SimulIDE.Plugin.AppIface/1.0" )
    Q_INTERFACES( AppIface )

    public:
        void initialize() override;
        void terminate() override;
};

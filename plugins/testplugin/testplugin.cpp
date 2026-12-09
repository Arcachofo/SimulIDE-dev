/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "testplugin.h"

void TestPlugin::initialize()
{
    qDebug() << "TestPlugin: initialize() called, plugin is loaded";
}

void TestPlugin::terminate()
{
    qDebug() << "TestPlugin: terminate() called";
}

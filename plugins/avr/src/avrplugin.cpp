/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "avrplugin.h"
#include "avrcreator.h"
#include "mcucreator.h"
#include "componentlist.h"

void AvrPlugin::initialize()
{
    McuCreator::registerMcuCreator( "AVR", new AvrCreator() );

    ComponentList::self()->addLibraryItem( new LibraryItem( "AVR", "Micro", "ic2.png", "AVR", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/avr") );
}

void AvrPlugin::terminate()
{
}

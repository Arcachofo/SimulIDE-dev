/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picplugin.h"
#include "piccreator.h"
#include "mcucreator.h"
#include "componentlist.h"

void PicPlugin::initialize()
{
    // Core prefix used by McuCreator to select PicCreator for Pic12, Pic14 and Pic14e
    McuCreator::registerMcuCreator( "Pic", new PicCreator() );

    ComponentList::self()->addLibraryItem( new LibraryItem( "PIC", "Micro", "ic2.png", "PIC", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/pic") );
}

void PicPlugin::terminate()
{
}

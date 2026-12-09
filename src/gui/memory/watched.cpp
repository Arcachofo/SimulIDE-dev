/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "watched.h"
#include "watcher.h"

Watched::Watched()
{
    m_display = nullptr;
    m_watcher = nullptr;
}
Watched::~Watched()
{
    //if( m_watcher ) m_watcher->deleteLater();
}

void Watched::createWatcher( bool proxy )
{
    if( !m_watcher ) m_watcher = new Watcher( nullptr, this, proxy );
}

void Watched::setWatchedRegisters( QStringList regs )
{
    m_watcher->setRegisters( regs );
}

void Watched::addWatchedVariable( QString name, QString type, QString unit )
{
    m_watcher->addVariable( name, type, unit );
}

void Watched::addWatchedRegister( QString name, QString type, QString unit )
{
    m_watcher->addRegister( name, type, unit );
}

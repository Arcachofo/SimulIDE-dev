/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QFileInfo>
#include <QLibrary>
#include <QPluginLoader>

#include "pluginmanager.h"
#include "appiface.h"

PluginManager* PluginManager::m_pSelf = nullptr;

PluginManager* PluginManager::self()
{
    if( !m_pSelf ) m_pSelf = new PluginManager();
    return m_pSelf;
}

PluginManager::PluginManager()
             : QObject( qApp )
{
    connect( qApp, &QCoreApplication::aboutToQuit, this, &PluginManager::terminatePlugins );
}
PluginManager::~PluginManager(){ }

int PluginManager::loadPlugins( QDir pluginsDir )
{
    m_loadErrors.remove( pluginsDir.absolutePath() );

    pluginsDir.setNameFilters( QStringList( {"*.so", "*.dll"} ) );
    QFileInfoList infoList = pluginsDir.entryInfoList( QDir::Files, QDir::Name );
    if( infoList.isEmpty() ) return 0;

    qDebug() << "\n     Loading Plugins at:\n" << pluginsDir.absolutePath() << "\n";

    int loaded = 0;

    for( const QFileInfo& fi : infoList )
    {
        if( !QLibrary::isLibrary( fi.fileName() ) ) continue;   // Platform shared lib suffix

        QString name = fi.baseName();
        if( m_plugins.contains( name ) ) continue;               // Already loaded

        QPluginLoader* loader = new QPluginLoader( fi.absoluteFilePath(), this );
        QObject* plugin = loader->instance();

        if( !plugin )
        {
            qWarning() << "Plugin FAILED:" << name << loader->errorString();
            m_loadErrors[ pluginsDir.absolutePath() ].append( fi.fileName()+": "+loader->errorString() );
            delete loader;
            continue;
        }

        AppIface* iface = qobject_cast<AppIface*>( plugin );
        if( !iface )
        {
            qWarning() << "Plugin FAILED:" << name << "does not implement AppIface";
            m_loadErrors[ pluginsDir.absolutePath() ].append( fi.fileName()+": "+tr("not a SimulIDE plugin") );
            loader->unload();
            delete loader;
            continue;
        }

        iface->initialize();
        m_plugins.insert( name, loader );
        loaded++;
        qDebug() << "    Plugin loaded:" << name;
    }
    //qDebug() << "\n";

    return loaded;
}

void PluginManager::terminatePlugins()
{
    // Loaders are kept until process exit; unloading is not supported
    for( QPluginLoader* loader : m_plugins )
    {
        AppIface* iface = qobject_cast<AppIface*>( loader->instance() );
        if( iface ) iface->terminate();
    }
}

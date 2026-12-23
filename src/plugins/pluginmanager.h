/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QObject>
#include <QHash>
#include <QDir>
#include <QStringList>

class QPluginLoader;

// Loads AppIface plugins from <application dir>/data/plugins
class PluginManager : public QObject
{
    Q_OBJECT

    public:
        static PluginManager* self();

        // Scan the plugins folder and load every new plugin found.
        // Safe to call more than once; already loaded plugins are skipped.
        // Returns the number of plugins loaded by this call.
        int loadPlugins( QDir pluginsDir );

        // True if the plugin with this library base name (e.g. "avr") is loaded.
        bool isLoaded( const QString& name ) { return m_plugins.contains( name ); }

        // Errors of the plugins that failed in the last scan of this folder,
        // one "<library file>: <reason>" per plugin. Empty if all of them loaded.
        QStringList loadErrors( const QDir& pluginsDir ) const { return m_loadErrors.value( pluginsDir.absolutePath() ); }

    private slots:
        void terminatePlugins();

    private:
        PluginManager();
        ~PluginManager();

        static PluginManager* m_pSelf;

        QHash<QString, QPluginLoader*> m_plugins;
        QHash<QString, QStringList>    m_loadErrors; // Folder absolute path -> errors
};

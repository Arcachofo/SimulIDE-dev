/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>

#include "espressifassets.h"

static QString cacheDir()
{
    QString base = QStandardPaths::writableLocation( QStandardPaths::GenericCacheLocation );
    if( base.isEmpty() ) base = QDir::tempPath();
    return base + "/simulide/espressif";
}

static bool ensureCacheDir( const QString& path )
{
    if( QDir( path ).mkpath( "." ) ) return true;
    qWarning() << "Espressif: cannot create" << path;
    return false;
}

// Copy resource resPath to target unless an equal-size copy already exists.
static bool extractFile( const QString& resPath, const QString& target, bool executable )
{
    QFile src( resPath );
    if( !src.exists() )
    {
        qWarning() << "Espressif: embedded file not found" << resPath;
        return false;
    }

    QFileInfo ti( target );
    if( !ti.exists() || ti.size() != src.size() )
    {
        // Copy to a temporary name first, so an interrupted copy never leaves a partial file
        const QString tmp = target + ".tmp";
        QFile::remove( tmp );
        if( !src.copy( tmp ) )
        {
            qWarning() << "Espressif: cannot extract" << resPath << "to" << tmp;
            return false;
        }
        QFile::remove( target );
        if( !QFile::rename( tmp, target ) )
        {
            qWarning() << "Espressif: cannot move" << tmp << "to" << target;
            QFile::remove( tmp );
            return false;
        }
    }

    // Resources are read-only, the copy must be writable by the owner (QEMU may write eFuse images)
    QFile::Permissions perms = QFile::ReadOwner | QFile::WriteOwner
                             | QFile::ReadGroup | QFile::ReadOther;
    if( executable ) perms |= QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther;
    QFile::setPermissions( target, perms );
    return true;
}

QString espressifQemuPath( const QString& name )
{
    static QHash<QString, QString> paths;
    if( paths.contains( name ) ) return paths.value( name );

    const QString dir = cacheDir();
    if( !ensureCacheDir( dir ) ) return QString();

#ifdef _WIN32
    const QString fileName = name + ".exe";
#else
    const QString fileName = name;
#endif
    const QString target = dir + "/" + fileName;

    if( !extractFile( ":/espressif/bin/" + name, target, true ) ) return QString();

    const QString path = dir + "/" + name;   // QemuDevice::runQemu appends ".exe" on Windows
    paths.insert( name, path );
    return path;
}

QString espressifRomDir()
{
    static QString dir;
    if( !dir.isEmpty() ) return dir;

    const QString romDir = cacheDir() + "/rom/bin";
    if( !ensureCacheDir( romDir ) ) return QString();

    QDir src( ":/espressif/bin/esp32/rom/bin" );
    const QStringList files = src.entryList( QDir::Files );
    if( files.isEmpty() )
    {
        qWarning() << "Espressif: embedded ROM images not found";
        return QString();
    }
    for( const QString& file : files )
        extractFile( src.filePath( file ), romDir + "/" + file, false );

    dir = romDir;
    return dir;
}

QString espressifEfusePath()
{
    static QString path;
    if( !path.isEmpty() ) return path;

    const QString dir = cacheDir();
    if( !ensureCacheDir( dir ) ) return QString();

    const QString target = dir + "/esp32.efuse";
    if( !extractFile( ":/espressif/bin/esp32/esp32.efuse", target, false ) ) return QString();

    path = target;
    return path;
}

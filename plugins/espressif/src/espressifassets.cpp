/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QCryptographicHash>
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

static bool sameContent( const QString& pathA, const QString& pathB )
{
    QFile a( pathA );
    QFile b( pathB );
    if( a.size() != b.size() ) return false;
    if( !a.open( QIODevice::ReadOnly ) || !b.open( QIODevice::ReadOnly ) ) return false;
    return a.readAll() == b.readAll();
}

// Copy resource resPath to target unless an equal copy already exists.
// writable: QEMU can modify the copy, so keep it if it has the same size.
static bool extractFile( const QString& resPath, const QString& target, bool executable, bool writable=false )
{
    QFile src( resPath );
    if( !src.exists() )
    {
        qWarning() << "Espressif: embedded file not found" << resPath;
        return false;
    }

    QFileInfo ti( target );
    bool upToDate = ti.exists() && ( writable ? ti.size() == src.size()
                                              : sameContent( resPath, target ) );
    if( !upToDate )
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

    // Remove files left by older releases (e.g. the ESP8266 ROM, no longer bundled),
    // so QEMU does not find them in this folder.
    QDir cache( romDir );
    for( const QString& file : cache.entryList( QDir::Files ) )
        if( !files.contains( file ) ) cache.remove( file );

    dir = romDir;
    return dir;
}

QString espressifResourceFile( const QString& resPath )
{
    static const QString prefix = ":/espressif/";
    if( !resPath.startsWith( prefix ) ) return QString();

    const QString target = cacheDir() + "/" + resPath.mid( prefix.size() );
    const QFileInfo targetInfo( target );
    if( !ensureCacheDir( targetInfo.absolutePath() ) ) return QString();

    if( !extractFile( resPath, target, false ) ) return QString();

    // Notices and license texts in the same resource folder go with the file
    QDir src( QFileInfo( resPath ).path() );
    for( const QString& file : src.entryList( { "*NOTICE*.txt", "LICENSE*.txt" }, QDir::Files ) )
        extractFile( src.filePath( file ), targetInfo.absolutePath() + "/" + file, false );

    return target;
}

QString espressifEfusePath()
{
    static QString path;
    if( !path.isEmpty() ) return path;

    const QString dir = cacheDir();
    if( !ensureCacheDir( dir ) ) return QString();

    const QString target = dir + "/esp32.efuse";
    if( !extractFile( ":/espressif/bin/esp32/esp32.efuse", target, false, true ) ) return QString();

    path = target;
    return path;
}

// ESP8266 mask ROM ---------------------------------------------------------
// The ESP8266 ROM has no license that allows redistribution, so it is not
// bundled: the user installs a dump of their own chip's ROM once.

static const qint64 esp8266RomSize = 0x10000;   // 64 KB at 0x40000000

// SHA-256 of a known-good ESP8266 ROM dump (used only to warn about other versions)
static const char esp8266RomSha256[] =
    "32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68";

QString espressifUserRomDir()
{
    QString base = QStandardPaths::writableLocation( QStandardPaths::AppDataLocation );
    if( base.isEmpty() ) return QString();
    const QString dir = base + "/espressif/rom";
    if( !ensureCacheDir( dir ) ) return QString();
    return dir;
}

bool espressifHasEsp8266Rom()
{
    const QString dir = espressifUserRomDir();
    if( dir.isEmpty() ) return false;
    return QFileInfo( dir + "/esp8266.rom" ).size() == esp8266RomSize;
}

bool espressifInstallEsp8266Rom( const QString& srcPath, QString* message )
{
    QFile src( srcPath );
    if( !src.open( QIODevice::ReadOnly ) )
    {
        if( message ) *message = QString("Cannot read %1").arg( srcPath );
        return false;
    }
    if( src.size() < esp8266RomSize )
    {
        if( message ) *message = QString("%1 is too small: the ESP8266 ROM is %2 bytes (64 KB).")
                                     .arg( srcPath ).arg( esp8266RomSize );
        return false;
    }
    const QByteArray data = src.read( esp8266RomSize );
    src.close();

    const QString dir = espressifUserRomDir();
    if( dir.isEmpty() )
    {
        if( message ) *message = "Cannot create the SimulIDE data folder.";
        return false;
    }
    const QString target = dir + "/esp8266.rom";
    const QString tmp    = target + ".tmp";

    // Write to a temporary name first, so a failed copy never leaves a partial ROM
    QFile::remove( tmp );
    QFile out( tmp );
    if( !out.open( QIODevice::WriteOnly ) || out.write( data ) != data.size() )
    {
        if( message ) *message = QString("Cannot write %1").arg( tmp );
        out.close();
        QFile::remove( tmp );
        return false;
    }
    out.close();
    QFile::remove( target );
    if( !QFile::rename( tmp, target ) )
    {
        if( message ) *message = QString("Cannot write %1").arg( target );
        QFile::remove( tmp );
        return false;
    }
    QFile::setPermissions( target, QFile::ReadOwner | QFile::WriteOwner
                                 | QFile::ReadGroup | QFile::ReadOther );

    const QByteArray hash = QCryptographicHash::hash( data, QCryptographicHash::Sha256 ).toHex();
    if( message )
    {
        if( hash == esp8266RomSha256 ) *message = QString("ESP8266 ROM installed in %1").arg( target );
        else *message = QString("ESP8266 ROM installed in %1\n\n"
                                "Warning: this ROM is not the known version (SHA-256 %2). "
                                "Firmware may not boot if it is not a complete ESP8266 ROM dump.")
                            .arg( target, QString::fromLatin1( hash ) );
    }
    return true;
}

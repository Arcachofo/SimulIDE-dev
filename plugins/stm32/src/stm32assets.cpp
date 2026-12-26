/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#include "stm32assets.h"

static bool sameContent( const QString& pathA, const QString& pathB )
{
    QFile a( pathA );
    QFile b( pathB );
    if( a.size() != b.size() ) return false;
    if( !a.open( QIODevice::ReadOnly ) || !b.open( QIODevice::ReadOnly ) ) return false;
    return a.readAll() == b.readAll();
}

QString stm32QemuPath()
{
    static QString path;
    if( !path.isEmpty() ) return path;

    QFile src( ":/stm32/bin/qemu-system-arm" );
    if( !src.exists() )
    {
        qWarning() << "Stm32: embedded qemu-system-arm not found";
        return QString();
    }

    QString base = QStandardPaths::writableLocation( QStandardPaths::GenericCacheLocation );
    if( base.isEmpty() ) base = QDir::tempPath();
    QDir dir( base + "/simulide/stm32" );
    if( !dir.mkpath( "." ) )
    {
        qWarning() << "Stm32: cannot create" << dir.path();
        return QString();
    }

#ifdef _WIN32
    const QString fileName = "qemu-system-arm.exe";
#else
    const QString fileName = "qemu-system-arm";
#endif
    const QString target = dir.filePath( fileName );

    // Different versions of qemu can have the same size
    if( !QFile::exists( target ) || !sameContent( src.fileName(), target ) )
    {
        // Copy to a temporary name first, so an interrupted copy never leaves a partial binary
        const QString tmp = target + ".tmp";
        QFile::remove( tmp );
        if( !src.copy( tmp ) )
        {
            qWarning() << "Stm32: cannot extract qemu to" << tmp;
            return QString();
        }
        QFile::remove( target );
        if( !QFile::rename( tmp, target ) )
        {
            qWarning() << "Stm32: cannot move qemu to" << target;
            QFile::remove( tmp );
            return QString();
        }
    }

    const QFile::Permissions exec = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                  | QFile::ReadGroup | QFile::ExeGroup
                                  | QFile::ReadOther | QFile::ExeOther;
    QFile::setPermissions( target, exec );

    path = dir.filePath( "qemu-system-arm" );   // QemuDevice::runQemu appends ".exe" on Windows
    return path;
}

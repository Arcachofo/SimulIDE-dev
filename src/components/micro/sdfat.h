/***************************************************************************
 *   Copyright (C) 2026 by ElectronicWings                                 *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

/*   Modified 2026 by Santiago González                                    *
 *   santigoro@gmail.com                                                   *
 *                                                                         */

#pragma once

#include <QString>
#include <QVector>
#include <QByteArray>

class QIODevice;

// Minimal FAT support for the SdCard component.
//
// The browser build has no way to obtain a formatted disk image: the user
// cannot create one, and there is nothing to browse to. So SimulIDE makes the
// card itself (createImage) and reads back whatever the sketch wrote
// (extractFiles), which is what turns a raw block device into files the user
// can actually download.
namespace SdFat
{
    struct Entry{
        QString    path;   // relative to the card root, '/' separated
        QByteArray data;
    };

    // One item of a directory listing (see listDir).
    struct DirEntry{
        QString name;
        bool    isDir = false;
        quint32 size  = 0;

        // Lets a viewer poll and redraw only on a real change.
        bool operator==( const DirEntry& o ) const
        { return name == o.name && isDir == o.isDir && size == o.size; }
        bool operator!=( const DirEntry& o ) const { return !(*this == o); }
    };

    // Blank card: MBR + one empty FAT16 partition, the layout real SD cards
    // ship with. sizeBytes must be a multiple of 512 KB — SdCard reports
    // capacity through a CSD v2 c_size field counted in those units.
    bool createImage( const QString& path, qint64 sizeBytes, QString* error=nullptr );

    // Every file in the volume, subdirectories walked recursively. Empty when
    // the card holds no files or is not a FAT volume we understand: callers
    // fall back to offering the raw image.
    QVector<Entry> extractFiles( QIODevice* img );

    // True when the card root holds no files or directories (a freshly
    // formatted card). Cheaper than extractFiles(): reads the root only.
    bool isEmpty( QIODevice* img );

    // ---- directory operations, for the card explorer -----------------------
    // dirPath is '/' separated and relative to the card root; "" is the root
    // itself. Every write needs the device open read/write with nothing using
    // the volume — power the circuit off first.

    // Contents of one directory, folders and files, not recursive.
    QVector<DirEntry> listDir( QIODevice* img, const QString& dirPath, bool* ok=nullptr );

    // Contents of one file.
    QByteArray readFile( QIODevice* img, const QString& filePath, bool* ok=nullptr );

    // Write a file into dirPath, so a sketch finds it already there (data
    // files, configs, web assets...). A file of the same name is replaced.
    // Long names get VFAT entries plus a unique 8.3 alias.
    bool addFile( QIODevice* img, const QString& dirPath, const QString& name,
                  const QByteArray& data, QString* error=nullptr );

    // Create a subdirectory (with its "." and ".." entries) inside dirPath.
    bool makeDir( QIODevice* img, const QString& dirPath, const QString& name,
                  QString* error=nullptr );

    // Rename a file or folder within its directory. Contents are untouched:
    // only the parent's entries change.
    bool renameEntry( QIODevice* img, const QString& dirPath, const QString& oldName,
                      const QString& newName, QString* error=nullptr );

    // Delete a file, or a folder with everything inside it (recursive).
    bool removeEntry( QIODevice* img, const QString& dirPath, const QString& name,
                      QString* error=nullptr );
}

/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>

// Embedded assets are Qt resources (":/espressif/...") but QProcess and the
// QEMU -L option need real files. These helpers copy them to a per-user
// cache folder (~/.cache/simulide/espressif on Linux) once per process.
// An existing copy is reused if its size matches the resource.
// Returned paths are empty strings on failure.

// Path to an embedded QEMU binary, e.g. "qemu-system-xtensa".
// Returns the path without ".exe" on Windows, because QemuDevice::runQemu appends it.
QString espressifQemuPath( const QString& name );

// Folder with the ESP ROM images, used as the QEMU -L argument.
QString espressifRomDir();

// Real path of a file embedded in the plugin (":/espressif/..."), e.g. a firmware
// used by a subcircuit. It is extracted to the cache with the same relative path,
// together with any *NOTICE*.txt and LICENSE*.txt files in the same resource folder.
QString espressifResourceFile( const QString& resPath );

// Default eFuse image used when the firmware has no ".efuse" file next to it.
QString espressifEfusePath();

// ESP8266 mask ROM, supplied by the user (it is not bundled).
// Folder with the user's "esp8266.rom", used as a second QEMU -L argument
// (QStandardPaths::AppDataLocation + "/espressif/rom", created on demand).
QString espressifUserRomDir();

// True if the user has installed an ESP8266 ROM (64 KB).
bool espressifHasEsp8266Rom();

// Copies the first 64 KB of srcPath to the user ROM folder as "esp8266.rom".
// message gets the result text, including a warning if the ROM is not the known version.
bool espressifInstallEsp8266Rom( const QString& srcPath, QString* message );

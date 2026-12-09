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

// Default eFuse image used when the firmware has no ".efuse" file next to it.
QString espressifEfusePath();

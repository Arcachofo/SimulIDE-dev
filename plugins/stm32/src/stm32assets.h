/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>

// The QEMU binary is embedded in the plugin as a Qt resource (":/stm32/bin/...")
// but QProcess needs a real file. This helper copies it to a per-user cache
// folder (~/.cache/simulide/stm32 on Linux) once per process.
// An existing copy is reused if its size matches the resource.
// Returns an empty string on failure.

// Path to the embedded qemu-system-arm binary.
// Returns the path without ".exe" on Windows, because QemuDevice::runQemu appends it.
QString stm32QemuPath();

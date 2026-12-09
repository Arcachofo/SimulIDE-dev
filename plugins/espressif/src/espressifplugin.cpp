/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDir>

#include "espressifplugin.h"
#include "esp32.h"
#include "esp32c3.h"
#include "esp32s3.h"
#include "esp8266.h"
#include "qemudevice.h"
#include "itemlibrary.h"
#include "componentlist.h"

// Factories for QemuDevice::registerDevice(). Device name is the full name, e.g. "Esp32C3"
static Component* newEsp32( QString type, QString id, QString device )
{ return new Esp32( type, id, device ); }

static Component* newEsp32C3( QString type, QString id, QString device )
{ return new Esp32C3( type, id, device ); }

static Component* newEsp32S3( QString type, QString id, QString device )
{ return new Esp32S3( type, id, device ); }

static Component* newEsp8266( QString type, QString id, QString device )
{ return new Esp8266( type, id, device ); }

void EspressifPlugin::initialize()
{
    QemuDevice::registerDevice( "Esp32",    newEsp32 );
    QemuDevice::registerDevice( "Esp32C3",  newEsp32C3 );
    QemuDevice::registerDevice( "Esp32S3",  newEsp32S3 );
    QemuDevice::registerDevice( "Esp8266",  newEsp8266 );

    // Library category, same as the host used to add
    ComponentList::self()->addLibraryItem( new LibraryItem( "Espressif", "Micro", "ic2.png", "Espressif", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/espressif") );
}

void EspressifPlugin::terminate()
{
}

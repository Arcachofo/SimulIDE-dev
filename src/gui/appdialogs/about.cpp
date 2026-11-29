/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDesktopServices>
#include <QTabBar>

#include "about.h"

AboutDialog::AboutDialog( QWidget* parent )
           : QDialog( parent )
{
    setupUi(this);

    setWindowFlags( Qt::Window | Qt::WindowTitleHint | Qt::Tool
                   | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint );

    version->setText( QString( APP_VERSION )+" at Rev "+QString( REVNO ) );
    compiled->setText( QString( BUILDDATE )+" (dd-MM-yy)" );
    icon->setPixmap( QPixmap(":/simulide.png") );
}

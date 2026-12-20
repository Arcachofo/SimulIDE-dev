/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "labelval.h"
#include "mainwindow.h"
#include "thememanager.h"

LabelVal::LabelVal( QWidget* parent )
        : QWidget( parent )
{
    setupUi( this );

    ThemeManager::self()->onThemeChange( this, [this](){
        ThemeManager::self()->setTextColor( label, QColor( 85, 0, 127 ), QColor( 200, 150, 255 ) );
    });

    //float scale = MainWindow::self()->fontScale();
    //QFont font = label->font();
    //font.setPixelSize( 11.0*scale );
    //label->setFont( font );
}

void LabelVal::setLabelVal( QString caption )
{
    label->setText( caption );
}


/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "installinfo.h"

#include <QTextCursor>

#include "mainwindow.h"

InstallInfo::InstallInfo( InstallItem* parent )
           : QDialog( (QWidget*)parent )
{
    setupUi( this );

    setAttribute( Qt::WA_DeleteOnClose );
    setMinimumSize( 380, 420 );

    float scale = MainWindow::self()->fontScale();
    QFont font;
    font.setFamily( MainWindow::self()->defaultFontName() );
    font.setPixelSize( 14*scale );
    font.setBold( true );
    tittleLabel->setFont( font );
    tittleLabel->setTextFormat( Qt::PlainText );

    font.setPixelSize( 12*scale );
    font.setBold( false );
    statusLabel->setFont( font );
    descLabel->setFont( font );
    authorLabel->setFont( font );

    font.setPixelSize( 11*scale );
    listEdit->setFont( font );
}

void InstallInfo::setHeader( const QString& name, const QString& status,
                             const QString& description, const QString& author )
{
    tittleLabel->setText( name );
    statusLabel->setText( status );

    descLabel->setText( description );
    descLabel->setVisible( !description.trimmed().isEmpty() );

    authorLabel->setText( "**By:** " + author );
    authorLabel->setVisible( !author.trimmed().isEmpty() );
}

void InstallInfo::setBodyText( const QString& text )
{
    listEdit->setPlainText( text );
    listEdit->moveCursor( QTextCursor::Start );
}

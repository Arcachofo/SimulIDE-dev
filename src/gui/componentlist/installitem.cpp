/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPushButton>
#include <QDebug>
#include <unistd.h>

#include "installitem.h"
#include "installinfo.h"
#include "installer.h"
#include "mainwindow.h"
#include "thememanager.h"

InstallItem::InstallItem( Installer* parent, QString item )
           : QWidget( (QWidget*)parent )
{
    m_Installer = parent;
    m_infoWidget = nullptr;

    m_version     = 0;
    m_versionNext = 0;

    setupUi( this );

    QObject::connect( installButton, &QPushButton::clicked, [=](){ installClicked(); } );
    QObject::connect( updtButton   , &QPushButton::clicked, [=](){ updateClicked(); } );
    QObject::connect( infoButton   , &QPushButton::clicked, [=](){ infoClicked(); } );

    setItem( item );
}

bool InstallItem::shouldUpdate( int64_t installedVersion )
{
    m_version = installedVersion;

    if( installedVersion == 0 )
    {
        setButtonState( bInstall );
        return false;
    }
    if( installedVersion < m_versionNext )
    {
        setButtonState( bUpdate );
        return true;
    }
    setButtonState( bUninstall );
    return false;
}

void InstallItem::setItem( QString itemStr )
{
    m_itemStr = itemStr;

    float scale = MainWindow::self()->fontScale();
    QFont font;
    font.setFamily( MainWindow::self()->defaultFontName() );

    font.setPixelSize( 11*scale );
    textEdit->setFont( font );

    infoButton->setIcon(ThemeManager::self()->icon(":/help.svg"));
    infoButton->setToolTip( tr("Information") );
    QPalette pi = infoButton->palette();
    pi.setColor( QPalette::Button, "#DDDDDD" );
    infoButton->setPalette( pi );
    //infoButton->setStyleSheet( "background-color:#CCCCCC" );

    updtButton->setIcon(ThemeManager::self()->icon(":/reset.svg"));
    updtButton->setToolTip( tr("Update") );

    QStringList set = itemStr.split(";");
    for( QString& field : set ) field = field.trimmed();

    m_name = set.at(0);

    QString header = "#### ";

    QPalette p = setNameEdit->palette();


    if( set.size() < 4 )
    {
        installButton->hide();
        infoButton->hide();
        updtButton->hide();
        gridLayout->setContentsMargins(2,2,2,2);

        font.setPixelSize( 13*scale );
        setNameEdit->setFont( font );

        p.setColor( QPalette::Base, QColor( 220, 235, 240 ) );
        p.setColor( QPalette::Window, QColor( 220, 235, 240 ) );
        p.setColor( QPalette::Text, QColor( 50, 70, 100 ) );
        setNameEdit->setPalette( p );

        this->setAutoFillBackground( true );
        this->setPalette( p );

        textEdit->setVisible( false );

        header = "### ";
    }
    else{
        m_description = set.at(1);
        m_file = set.at(2);
        m_versionNext = set.at(3).toLongLong();
        m_version = 0;

        if( set.size() > 4 ) m_depends = set.at(4);
        if( set.size() > 5 ) m_author  = set.at(5);

        font.setPixelSize( 12*scale );
        setNameEdit->setFont( font );

        p.setColor( QPalette::Text, QColor( 80, 90, 110 ) );
        setNameEdit->setPalette( p );

        textEdit->setMarkdown( m_description );

        //setButtonState( bInstall );
    }
    //QString md = header+m_name+"\n"+m_description;
    //md.replace("<br>","\n");

    setNameEdit->setMarkdown( header+m_name );
}

void InstallItem::infoClicked()
{
    if( !m_infoWidget )
    {
        QStringList items = m_Installer->getGroupItems( m_name );
        m_infoWidget = new InstallInfo( this , m_description, m_author, items );
        m_infoWidget->setWindowTitle( m_name );
    }
    m_infoWidget->show();
}

void InstallItem::updateClicked()
{
    if( m_buttonState == bUpdate ) install();
}

void InstallItem::installClicked()
{
    switch( m_buttonState )
    {
        case bInstall: install(); break;
        case bUpdate:
        case bUninstall:
            m_Installer->unInstallItem( m_name );
            m_version = 0;
            setButtonState( bInstall );
            break;
    }
}

void InstallItem::install()
{
    /*if( !m_depends.isEmpty() )
    {
        /// TODO: implement multiple dependencies. m_depends = CSV of depends
        m_Installer->installItem( m_depends );
        waitUntillInstalled();
    }*/
    m_Installer->installItem( m_name );
    // Installed state is only applied by Installer via updated() on confirmed success.
}

void InstallItem::updated()
{
    m_version = m_versionNext;
    setButtonState( bUninstall );
}

void InstallItem::setBusy( bool busy )
{
    installButton->setEnabled( !busy );
    updtButton->setEnabled( !busy && m_buttonState == bUpdate );
    infoButton->setEnabled( !busy );
}

void InstallItem::setButtonState( buttonState_t state )
{
    m_buttonState = state;

    bool update = (state == bUpdate);
    updtButton->setEnabled( update );
    //qDebug() << "InstallItem::setButtonState" << m_name << update;
    QPalette pb = updtButton->palette();
    if( update ) pb.setColor( QPalette::Button, "#DDDD55" );
    else         pb.setColor( QPalette::Button, "#EEEEEE" );
    updtButton->setPalette( pb );

    QString color = "#CCCCCC";

    pb = installButton->palette();

    bool installed =(state != bInstall);
    if( installed )
    {
        installButton->setToolTip( tr("Uninstall") );
        installButton->setIcon( ThemeManager::self()->icon(":/remove.svg") );
        pb.setColor( QPalette::Button, "#FF8070" );
        if( update ) color = "#CCFFCC";
        else         color = "#EAFFEA";
    }else{
        installButton->setToolTip( tr("Install") );
        installButton->setIcon( ThemeManager::self()->icon(":/load.svg") );
        pb.setColor( QPalette::Button, "#30DD40" );
        color = "#F8F8FF";
    }
    installButton->setPalette( pb );
    //this->setStyleSheet( "background-color:"+color );
    QPalette p = setNameEdit->palette();
    p.setColor( QPalette::Base, color );
    p.setColor( QPalette::Window, color );
    this->setPalette( p );
    setNameEdit->setPalette( p );
    textEdit->setPalette( p );
}


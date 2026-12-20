/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPushButton>
#include <QDebug>
#include <QPointer>
#include <QDate>
#include <unistd.h>

#include "installitem.h"
#include "installinfo.h"
#include "installer.h"
#include "mainwindow.h"
#include "thememanager.h"

// Catalog versions are timestamps (YYMMDDHHMM); show the raw value plus the date.
static QString formatVersion( int64_t version )
{
    QString text = QString::number( version );

    if( text.length() == 10 )
    {
        int year   = text.mid( 0, 2 ).toInt();
        int month  = text.mid( 2, 2 ).toInt();
        int day    = text.mid( 4, 2 ).toInt();
        int hour   = text.mid( 6, 2 ).toInt();
        int minute = text.mid( 8, 2 ).toInt();
        QDate date( 2000 + year, month, day );
        if( date.isValid() && hour < 24 && minute < 60 )
            return QString( "%1 (%2)" ).arg( text ).arg( date.toString( "d MMM yyyy" ) );
    }
    return text;
}

static QMap<QString, Installer::SetItemInfo> contentsByName( const QVector<Installer::SetItemInfo>& contents )
{
    QMap<QString, Installer::SetItemInfo> byName;
    for( const Installer::SetItemInfo& item : contents ) byName.insert( item.name, item );
    return byName;
}

static QStringList categoryOrder( const QVector<Installer::SetItemInfo>& contents )
{
    QStringList order;
    for( const Installer::SetItemInfo& item : contents )
        if( !order.contains( item.category ) ) order.append( item.category );
    return order;
}

static QString displayCategory( const QString& category )
{
    return category.isEmpty() ? QObject::tr( "(none)" ) : category;
}

static QString itemText( const Installer::SetItemInfo& item )
{
    return item.info.isEmpty() ? item.name : item.name + " - " + item.info;
}

static QString groupedContentsText( const QVector<Installer::SetItemInfo>& contents )
{
    if( contents.isEmpty() ) return QObject::tr( "No components found in this set." );

    QString text;
    for( const QString& category : categoryOrder( contents ) )
    {
        int count = 0;
        for( const Installer::SetItemInfo& item : contents )
            if( item.category == category ) count++;

        text += QObject::tr( "%1 (%2)\n" ).arg( displayCategory( category ) ).arg( count );
        for( const Installer::SetItemInfo& item : contents )
            if( item.category == category ) text += "  " + itemText( item ) + "\n";
        text += "\n";
    }
    text += QObject::tr( "Total: %1 components" ).arg( contents.size() );
    return text;
}

// Names added/removed by an update, comparing by component name only.
static QString contentsChangesText( const QVector<Installer::SetItemInfo>& installed,
                                    const QVector<Installer::SetItemInfo>& latest )
{
    QMap<QString, Installer::SetItemInfo> installedByName = contentsByName( installed );
    QMap<QString, Installer::SetItemInfo> latestByName = contentsByName( latest );

    QString text;

    int added = 0;
    for( const Installer::SetItemInfo& item : latest )
        if( !installedByName.contains( item.name ) ) added++;

    text += QObject::tr( "New components (%1)\n" ).arg( added );
    if( !added ) text += "  (none)\n";
    for( const Installer::SetItemInfo& item : latest )
        if( !installedByName.contains( item.name ) ) text += "  " + itemText( item ) + "\n";

    int removed = 0;
    for( const Installer::SetItemInfo& item : installed )
        if( !latestByName.contains( item.name ) ) removed++;

    text += QObject::tr( "\nRemoved by this update (%1)\n" ).arg( removed );
    if( !removed ) text += "  (none)\n";
    for( const Installer::SetItemInfo& item : installed )
        if( !latestByName.contains( item.name ) ) text += "  " + itemText( item ) + "\n";

    text += "\n";
    return text;
}

InstallItem::InstallItem( Installer* parent, QString item )
           : QWidget( (QWidget*)parent )
{
    m_Installer = parent;
    m_infoWidget = nullptr;

    m_version     = 0;
    m_versionNext = 0;
    m_buttonState = bInstall;
    m_isHeader    = false;

    setupUi( this );

    QObject::connect( installButton, &QPushButton::clicked, [=](){ installClicked(); } );
    QObject::connect( updtButton   , &QPushButton::clicked, [=](){ updateClicked(); } );
    QObject::connect( infoButton   , &QPushButton::clicked, [=](){ infoClicked(); } );

    setItem( item );

    ThemeManager::self()->onThemeChange( this, [this](){ updateColors(); } );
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

    infoButton->setToolTip( tr("Information") );
    updtButton->setToolTip( tr("Update") );

    QStringList set = itemStr.split(";");
    for( QString& field : set ) field = field.trimmed();

    m_name = set.at(0);

    QString header = "#### ";

    m_isHeader = set.size() < 4;

    if( m_isHeader )
    {
        installButton->hide();
        infoButton->hide();
        updtButton->hide();
        gridLayout->setContentsMargins(2,2,2,2);

        font.setPixelSize( 13*scale );
        setNameEdit->setFont( font );

        this->setAutoFillBackground( true );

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

        textEdit->setMarkdown( m_description );

        //setButtonState( bInstall );
    }
    //QString md = header+m_name+"\n"+m_description;
    //md.replace("<br>","\n");

    setNameEdit->setMarkdown( header+m_name );

    updateColors();
}

QString InstallItem::infoStatusText() const
{
    switch( m_buttonState )
    {
        case bInstall:   return tr( "Not installed - latest version %1" ).arg( formatVersion( m_versionNext ) );
        case bUpdate:    return tr( "Update available - installed %1 -> latest %2" )
                                    .arg( formatVersion( m_version ), formatVersion( m_versionNext ) );
        case bUninstall: return tr( "Installed - up to date (%1)" ).arg( formatVersion( m_version ) );
    }
    return QString();
}

void InstallItem::infoClicked()
{
    if( m_infoWidget ) { delete m_infoWidget; m_infoWidget = nullptr; }

    InstallInfo* dialog = new InstallInfo( this );
    m_infoWidget = dialog;
    QObject::connect( dialog, &QObject::destroyed, this, [=](){ m_infoWidget = nullptr; } );

    dialog->setWindowTitle( m_name );
    dialog->setHeader( m_name, infoStatusText(), m_description, m_author );

    dialog->setBodyText( tr( "Loading contents..." ) );
    dialog->show();

    QPointer<InstallInfo> guard( dialog );
    QPointer<InstallItem> self( this );
    const buttonState_t state = m_buttonState;
    const QString name = m_name;
    const int64_t installedVersion = m_version;

    m_Installer->fetchSetInfo( name, m_versionNext,
        [self, guard, state, name, installedVersion]( bool ok, const Installer::SetInfoData& remote ){
        if( !self || !guard ) return;
        InstallItem* item = self.data();

        if( item->m_name != name ) return;
        if( item->m_buttonState != state ) { item->infoClicked(); return; }

        QString description = remote.description.isEmpty() ? item->m_description : remote.description;
        QString author = remote.author.isEmpty() ? item->m_author : remote.author;
        guard->setHeader( item->m_name, item->infoStatusText(), description, author );

        QString home = remote.home.isEmpty() ? QString() : InstallItem::tr( "Home: %1\n\n" ).arg( remote.home );

        if( !ok )
        {
            if( state == bInstall )
            {
                guard->setBodyText( InstallItem::tr(
                    "Could not load the contents of this set.\n\n"
                    "The component list for this version may not be published yet, or you may be offline." ) );
            }
            else
            {
                QVector<Installer::SetItemInfo> local = item->m_Installer->localSetContents( name );
                if( local.isEmpty() )
                {
                    guard->setBodyText( InstallItem::tr(
                        "Could not load the latest contents.\n\n"
                        "The component list for this version may not be published yet, or you may be offline." ) );
                }
                else
                {
                    guard->setBodyText( InstallItem::tr(
                        "Could not load the latest contents to compare.\nInstalled contents:\n\n" )
                        + groupedContentsText( local ) );
                }
            }
            return;
        }

        QString body = home;

        if( state == bUpdate )
        {
            // Baseline = contents of the installed version: the manifest
            // cached at install time if available, else the local XML.
            // (Plugin sets have no local XML; without a cached baseline
            // we simply show the latest list without added/removed info.)
            QVector<Installer::SetItemInfo> baseline;
            Installer::SetInfoData baselineData;
            if( item->m_Installer->cachedSetInfo( name, installedVersion, baselineData ) )
                baseline = baselineData.items;
            else
                baseline = item->m_Installer->localSetContents( name );

            if( !baseline.isEmpty() )
                body += contentsChangesText( baseline, remote.items );
        }

        body += groupedContentsText( remote.items );
        guard->setBodyText( body );
    } );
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
            if( m_Installer->unInstallItem( m_name ) )
            {
                m_version = 0;
                setButtonState( bInstall );
                if( m_infoWidget ) infoClicked();
            }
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
    if( m_infoWidget ) infoClicked();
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

    bool installed =(state != bInstall);
    installButton->setToolTip( installed ? tr("Uninstall") : tr("Install") );

    updateColors();
}

void InstallItem::updateColors()
{
    ThemeManager* tm = ThemeManager::self();

    QColor backColor, textColor;
    if( m_isHeader )
    {
        backColor = tm->color( QColor( 220, 235, 240 ), QColor(  30,  45,  55 ) );
        textColor = tm->color( QColor(  50,  70, 100 ), QColor( 170, 200, 230 ) );
    }else{
        bool update    = (m_buttonState == bUpdate);
        bool installed = (m_buttonState != bInstall);

        textColor = tm->color( QColor( 80, 90, 110 ), QColor( 185, 195, 215 ) );

        if( installed ) backColor = update ? tm->color( QColor( 0xCCFFCC ), QColor( 0x284628 ) )
                                           : tm->color( QColor( 0xEAFFEA ), QColor( 0x1E3223 ) );
        else            backColor = tm->color( QColor( 0xF8F8FF ), QColor( 0x23232D ) );

        auto setButtonColor = []( QWidget* button, QColor color ){
            QPalette pb = button->palette();
            pb.setColor( QPalette::Button, color );
            button->setPalette( pb );
        };
        setButtonColor( infoButton, tm->color( QColor( 0xDDDDDD ), QColor( 0x505050 ) ) );
        setButtonColor( updtButton, update ? tm->color( QColor( 0xDDDD55 ), QColor( 0x8C8C28 ) )
                                           : tm->color( QColor( 0xEEEEEE ), QColor( 0x464646 ) ) );
        setButtonColor( installButton, installed ? tm->color( QColor( 0xFF8070 ), QColor( 0xA04538 ) )
                                                 : tm->color( QColor( 0x30DD40 ), QColor( 0x208C2A ) ) );

        infoButton->setIcon( tm->icon(":/help.svg") );
        updtButton->setIcon( tm->icon(":/reset.svg") );
        installButton->setIcon( tm->icon( installed ? ":/remove.svg" : ":/load.svg" ) );
    }
    QPalette p = setNameEdit->palette();
    p.setColor( QPalette::Base  , backColor );
    p.setColor( QPalette::Window, backColor );
    p.setColor( QPalette::Text  , textColor );
    this->setPalette( p );
    setNameEdit->setPalette( p );
    textEdit->setPalette( p );
}


/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QSettings>
#include <QPushButton>
#include <QNetworkReply>
#include <QSet>
#include <QMessageBox>

#include "installer.h"
#include "componentlist.h"
#include "installitem.h"
#include "mainwindow.h"
#include "qzipreader.h"
#include "utils.h"

// Set names become directory names under the plugins dir; never let one escape it.
static bool isValidItemName( const QString& name )
{
    return !name.isEmpty() && name != "." && name != ".."
        && !name.contains( '/' ) && !name.contains( '\\' );
}

// Accept only 2xx HTTP responses; a missing status code leaves the decision to error().
static bool httpStatusOk( QNetworkReply* reply )
{
    QVariant status = reply->attribute( QNetworkRequest::HttpStatusCodeAttribute );
    if( !status.isValid() ) return true;
    int code = status.toInt();
    return code >= 200 && code < 300;
}

Installer::Installer( QWidget* parent )
         : QWidget( parent )
{
    setupUi(this);

    m_changed = false;

    installTable->horizontalHeader()->setStretchLastSection( true );
    installTable->setEditTriggers( QAbstractItemView::NoEditTriggers );

#ifdef Q_OS_LINUX
    m_osStr = "linux/";
#elif defined(Q_OS_WINDOWS)
    m_osStr = "windows/";
#elif defined(Q_OS_MACOS)
    m_osStr = "macos/";
#else
    m_osStr = "";
#endif

    m_compsUrl = "https://simulide.com/p/direct_downloads/components/";
    m_compsFile = "components.txt";

    m_compsDir.setPath( MainWindow::self()->getConfigPath("components") );
    if( !m_compsDir.exists() ) m_compsDir.mkpath(".");

    // Read installed state before loadList() so it knows what is installed.
    // m_items is still empty here; item versions/buttons are applied in loadList().
    QSettings* settings = MainWindow::self()->settings();
    QStringList installedList = settings->value("library/installed").toString().split(",");

    for( QString itemStr : installedList )
    {
        if( itemStr.isEmpty() ) continue;

        QStringList list = itemStr.split(";");
        if( list.size() < 2 ) continue;

        m_installed.insert( list.first(), list.at(1).toLongLong() );
    }

    loadList();
}

void Installer::loadList()
{
    QString compFile = m_compsDir.filePath( m_compsFile );
    QString replyStr = fileToString( compFile, "Installer::loadList" );

    QStringList setList = replyStr.split("\n"); // List of Component Sets

    // Close any open cell editor before row surgery. Wholesale teardown
    // (detach all + setRowCount(0)) corrupts the view's editor bookkeeping
    // and crashes in updateEditorGeometries() on the next layout pass.
    installTable->setCurrentIndex( QModelIndex() );

    QSet<QString> seen;
    m_changed = false;
    int row = 0;
    for( QString itemStr : setList )
    {
        if( itemStr.isEmpty() ) continue;

        QStringList list = itemStr.split(";");
        QString name = list.first().trimmed();

        if( !isValidItemName( name ) ) continue;
        if( seen.contains( name ) ) continue;
        seen.insert( name );

        InstallItem* item = nullptr;

        if( !m_items.contains( name ) )
        {
            item = new InstallItem( this, itemStr );

            m_items.insert( item->m_name, item );
            m_changed = true;
        }
        else
        {
            item = m_items.value( name );
            item->setItem( itemStr );
        }

        int actualRow = -1;
        for( int r = 0; r < installTable->rowCount(); ++r )
            if( installTable->cellWidget( r, 0 ) == item ) { actualRow = r; break; }

        if( actualRow < 0 )
        {
            actualRow = row;
            installTable->insertRow( actualRow );
            installTable->setCellWidget( actualRow, 0, item );
        }

        if( m_installed.contains( name ) )
        {
            if( item->shouldUpdate( m_installed.value( name ) ) ) m_changed = true;
        }
        else
        {
            item->shouldUpdate( 0 );
        }
        float scale = MainWindow::self()->fontScale();

        if( item->m_file.isEmpty() ) installTable->setRowHeight( actualRow, 25*scale );
        else                         installTable->setRowHeight( actualRow, 60*scale );

        row++;
    }

    // Drop sets that disappeared from the catalog.
    QStringList removed;
    for( QString name : m_items.keys() )
        if( !seen.contains( name ) ) removed.append( name );
    for( QString name : removed )
    {
        InstallItem* stale = m_items.take( name );
        for( int r = installTable->rowCount()-1; r >= 0; --r )
            if( installTable->cellWidget( r, 0 ) == stale )
            {
                installTable->removeCellWidget( r, 0 );
                installTable->removeRow( r );
                break;
            }
        delete stale;
    }
}

void Installer::loadInstalled()
{
    m_groupItemList.clear();

    for( QString item : m_installed.keys() )
    {
        if( !isValidItemName( item ) ) continue;

        QDir compSetDir = m_compsDir;
        if( !compSetDir.cd( item ) ) continue;
        ComponentList::self()->LoadCompSetAt( compSetDir );
        QStringList itemList = ComponentList::self()->getxmlItems();
        m_groupItemList.insert( item, itemList );
    }
}

void Installer::checkForUpdates( QString url )
{
    //QString version = MainWindow::self()->settings()->value("library/version").toString();
    //qDebug() << "version" << version;
    qDebug() << "Checking for Updates...";

    if( url.isEmpty() ) url = m_compsUrl+"dloadset.php?file="+m_compsFile;
    QNetworkRequest request( url );

    request.setAttribute( QNetworkRequest::RedirectPolicyAttribute
                        , QNetworkRequest::NoLessSafeRedirectPolicy );

    request.setTransferTimeout( 5000 );

    QNetworkReply* reply = m_manager.get( request );

    showDownloadProgress( reply );

    QObject::connect( reply, &QNetworkReply::finished,
                     [=](){ updtReady( reply ); } );
}

void Installer::showDownloadProgress( QNetworkReply* reply )
{
    if( !reply || !downloadProgress ) return;

    downloadProgress->setMaximum( 0 );
    downloadProgress->setValue( 0 );
    downloadProgress->show();

    QObject::connect( reply, &QNetworkReply::downloadProgress, this,
                      [=]( qint64 received, qint64 total ){
                          if( total > 0 ) { downloadProgress->setMaximum( total ); downloadProgress->setValue( received ); }
                          else downloadProgress->setMaximum( 0 );
                      } );
}

void Installer::updtReady( QNetworkReply* reply )
{
    if( !reply ) return;

    if( reply->error() == QNetworkReply::NoError && httpStatusOk( reply ) )
    {
        QString compFile = m_compsDir.filePath( m_compsFile );
        QString tmpFile  = compFile + ".tmp";

        QByteArray data = reply->readAll();
        QFile file( tmpFile );
        bool written = file.open( QIODevice::WriteOnly ) && file.write( data ) == data.size();
        file.close();

        if( written && ( !QFile::exists( compFile ) || QFile::remove( compFile ) ) && QFile::rename( tmpFile, compFile ) )
        {
            loadList();

            if( m_changed ) qDebug() << "Installer: Updates available";
            else            qDebug() << "Installer: Up to date";
        }else{
            QFile::remove( tmpFile );
            qDebug() << "Installer::updtReady ERROR: can't write file" << compFile ;
        }
    }
    else qDebug() << "Installer::updtReady ERROR:" << reply->errorString(); // There was a network error

    downloadProgress->hide();
    reply->deleteLater();
}

void Installer::installItem( QString itemName )
{
    if( !isValidItemName( itemName ) ) { qDebug() << "Installer::installItem invalid name:" << itemName; return; }
    if( m_downloading.contains( itemName ) ) return;

    InstallItem* item = m_items.value( itemName );
    if( !item ) { qDebug() << "Installer::installItem unknown item:" << itemName; return; }

    if( !item->m_depends.isEmpty() && !m_installed.contains( item->m_depends ) )
    {
        m_nextItem = itemName;
        itemName = item->m_depends;
        item = m_items.value( itemName );
        if( !item ) { qDebug() << "Installer::installItem unknown dependency:" << itemName;
                      m_nextItem.clear(); return; }
    }
    else m_nextItem.clear();

    if( m_downloading.contains( itemName ) ) return;

    qDebug() << "Installing Component Set:" << itemName;

    QString url = m_compsUrl+"dloadset.php?file="+m_osStr+item->m_file;
    QNetworkRequest request( url );

    request.setAttribute( QNetworkRequest::RedirectPolicyAttribute
                        , QNetworkRequest::NoLessSafeRedirectPolicy );

    request.setTransferTimeout( 30000 );

    QNetworkReply* reply = m_manager.get( request );

    m_downloading.insert( itemName );
    item->setBusy( true );

    showDownloadProgress( reply );

    QObject::connect( reply, &QNetworkReply::finished,
                     [=](){ itemDataReady( reply, item ); } );
}

void Installer::unInstallItem( QString itemName )
{
    if( !isValidItemName( itemName ) ) { m_installed.remove( itemName ); m_groupItemList.remove( itemName ); writeSettings(); return; }

    QDir compSetDir = m_compsDir;
    if( !itemName.isEmpty() && compSetDir.cd( itemName ) ) compSetDir.removeRecursively();
    m_installed.remove( itemName );
    m_groupItemList.remove( itemName );
    writeSettings();

    ComponentList::self()->createList();
}

void Installer::itemDataReady( QNetworkReply* reply, InstallItem* installingItem )
{
    if( !reply ) return;

    bool error = true;
    if( reply->error() == QNetworkReply::NoError && httpStatusOk( reply ) )
    {
        error = false;
    }
    else qDebug() << "Installer::itemDataReady QNetworkReply ERROR"; // There was a network error

    QByteArray data = reply->readAll();
    reply->deleteLater();

    if( !error && !installingItem ) {
        qDebug() << "Installer::itemDataReady: no install in progress";
        error = true;
    }

    bool success = false;
    QString itemName = installingItem ? installingItem->m_name : QString();

    if( !error )
    {
        QString zipFile = m_compsDir.filePath( installingItem->m_file );

        QFile file( zipFile );
        if( file.exists() ) QFile::remove( zipFile );

        if( file.open( QIODevice::WriteOnly | QIODevice::Append ))
        {
            file.write( data );
            file.close();

            // Extract to a staging dir first; the current install is only
            // replaced (via a backup swap) once the new zip proves valid.
            QString stagingPath = m_compsDir.filePath( ".staging-" + itemName );
            QString backupPath  = m_compsDir.filePath( ".backup-"  + itemName );
            QString targetPath  = m_compsDir.filePath( itemName );

            if( QDir(stagingPath).exists() ) QDir(stagingPath).removeRecursively();
            if( QDir(targetPath).exists() && QDir(backupPath).exists() ) QDir(backupPath).removeRecursively();
            m_compsDir.mkpath( ".staging-" + itemName );

            qZipReader qZip( zipFile );
            bool isExtracted = qZip.extractAll( stagingPath );

            QDir extractedDir( stagingPath );
            bool hasItemDir = extractedDir.cd( itemName );

            bool swapped = false;
            if( isExtracted && hasItemDir )
            {
                bool backedUp = !QDir(targetPath).exists() || QFile::rename( targetPath, backupPath );
                if( backedUp )
                {
                    swapped = QFile::rename( stagingPath + "/" + itemName, targetPath );
                    if( !swapped && QDir(backupPath).exists() )
                        QFile::rename( backupPath, targetPath );
                }
            }

            if( swapped )
            {
                success = true;

                m_installed.insert( itemName, installingItem->m_versionNext );
                writeSettings();
                installingItem->updated();
                qDebug() << itemName <<"Installed";

                ComponentList::self()->createList();
            }else{
                qDebug() << itemName << "Installer::itemDataReady ERROR extracting" << zipFile ;
            }

            QDir(stagingPath).removeRecursively();
            if( success && QDir(backupPath).exists() ) QDir(backupPath).removeRecursively();

            QFile::remove( zipFile );
        }else{
            qDebug() << "Installer::itemDataReady ERROR: can't write file" << zipFile ;
        }
    }

    if( installingItem ) installingItem->setBusy( false );

    if( !success && installingItem )
    {
        installingItem->shouldUpdate( m_installed.value( itemName, 0 ) );
        QMessageBox::warning( this, tr("Install failed"),
                              tr("Failed to install component set '%1'.").arg( itemName ) );
    }

    m_downloading.remove( itemName );
    downloadProgress->hide();

    if( success && !m_nextItem.isEmpty() ) {
        QString next = m_nextItem;
        m_nextItem.clear();
        installItem( next );
    } else m_nextItem.clear();
}

void Installer::on_updtButton_clicked()
{
    checkForUpdates();
}

void Installer::writeSettings()
{
    QString installed;

    for( QString itemName : m_installed.keys() )
        installed += itemName + ";" + QString::number( m_installed.value(itemName) ) + ",";

    QSettings* settings = MainWindow::self()->settings();
    settings->setValue("library/installed", installed );
    settings->sync();
}


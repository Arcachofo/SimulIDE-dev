/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QSettings>
#include <QPushButton>
#include <QNetworkReply>
#include <QSet>
#include <QMessageBox>
#include <QXmlStreamReader>
#include <QUrl>
#include <QDirIterator>
#include <QLockFile>
#include <QTextStream>

#include "installer.h"
#include "componentlist.h"
#include "filebrowser.h"
#include "filewidget.h"
#include "installitem.h"
#include "mainwindow.h"
#include "pluginmanager.h"
#include "qzipreader.h"
#include "utils.h"

// Set names become directory names under the plugins dir; never let one escape it.
static bool isValidItemName( const QString& name )
{
    return !name.isEmpty() && name != "." && name != ".."
        && !name.contains( '/' ) && !name.contains( '\\' );
}

// True if the dir contains at least one file (recursively). Unreadable dirs are
// reported as non-empty, so reconciliation never drops their settings entry.
static bool dirHasFiles( const QDir& dir )
{
    if( !QFileInfo( dir.path() ).isReadable() ) return true;

    QDirIterator it( dir.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories );
    return it.hasNext();
}

// Accept only 2xx HTTP responses; a missing status code leaves the decision to error().
static bool httpStatusOk( QNetworkReply* reply )
{
    QVariant status = reply->attribute( QNetworkRequest::HttpStatusCodeAttribute );
    if( !status.isValid() ) return true;
    int code = status.toInt();
    return code >= 200 && code < 300;
}

// Append a component to a set contents list, replacing any previous entry
// with the same name in place (last occurrence wins, first position kept).
static void addSetItem( QVector<Installer::SetItemInfo>& items,
                        const Installer::SetItemInfo& item )
{
    if( item.name.isEmpty() ) return;

    for( Installer::SetItemInfo& existing : items )
    {
        if( existing.name == item.name ) { existing = item; return; }
    }
    items.append( item );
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
    m_compsFile = "components2.txt";

    m_compsDir.setPath( MainWindow::self()->getConfigPath("components2") );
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

    // Destructive cleanup must not race another running instance's installs.
    m_cleanupLock = new QLockFile( m_compsDir.filePath( ".cleanup.lock" ) );
    bool canClean = m_cleanupLock->tryLock( 0 );
    if( canClean ) reconcileInstalledSets();
    else qDebug() << "Installer: another instance is running, skipping components cleanup";

    loadList();

    if( canClean )
    {
        reportOrphanSets();
        pruneInfoCache();
    }
}

Installer::~Installer()
{
    delete m_cleanupLock;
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
    for( QString item : m_installed.keys() )
    {
        if( !isValidItemName( item ) ) continue;

        QDir compSetDir = m_compsDir;
        if( !compSetDir.cd( item ) ) continue;
        ComponentList::self()->LoadCompSetAt( compSetDir );
    }
}

QMap<QString, QString> Installer::exampleDirs() const
{
    QMap<QString, QString> dirs;
    for( const QString& name : m_installed.keys() )
    {
        if( !isValidItemName( name ) ) continue;

        QDir dir( m_compsDir.filePath( name+"/examples" ) );
        if( dir.exists() && dirHasFiles( dir ) ) dirs.insert( name, dir.absolutePath() );
    }
    return dirs;
}

void Installer::reconcileInstalledSets()
{
    QStringList entries = m_compsDir.entryList( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden );

    // Recover or remove leftovers of interrupted installs.
    for( const QString& entry : entries )
    {
        QString path = m_compsDir.filePath( entry );

        if( entry.startsWith( ".staging-" ) )
        {
            if( QDir( path ).removeRecursively() )
                qDebug() << "Installer: removed unfinished extraction" << entry;
        }
        else if( entry.startsWith( ".backup-" ) )
        {
            QString setName = entry.mid( 8 );
            QString target  = m_compsDir.filePath( setName );

            // Swap never completed: restore the last good install.
            if( !QDir( target ).exists() && m_installed.contains( setName ) )
            {
                if( QDir().rename( path, target ) )
                    qDebug() << "Installer: restored previous install of" << setName;
            }
            else if( QDir( path ).removeRecursively() ) // Swap completed (or set uninstalled): backup is stale
                qDebug() << "Installer: removed stale backup" << entry;
        }
        else if( entry.endsWith( ".zip" ) && QFileInfo( path ).isFile() )
        {
            if( QFile::remove( path ) )
                qDebug() << "Installer: removed leftover download" << entry;
        }
    }

    // Drop installed entries whose set no longer exists on disk.
    bool changed = false;
    for( QString name : m_installed.keys() )
    {
        if( isValidItemName( name ) )
        {
            QDir setDir = m_compsDir;
            if( setDir.cd( name ) && dirHasFiles( setDir ) ) continue;

            QDir dir( m_compsDir.filePath( name ) );
            if( dir.exists() ) dir.removeRecursively();
        }
        m_installed.remove( name );
        changed = true;
        qDebug() << "Installer: dropped installed entry" << name << "(missing or empty on disk)";
    }
    if( changed ) writeSettings();
}

void Installer::reportOrphanSets()
{
    for( const QFileInfo& fi : m_compsDir.entryInfoList( QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden ) )
    {
        QString name = fi.fileName();
        if( name.startsWith( "." ) ) continue;
        if( m_installed.contains( name ) ) continue;

        if( m_items.contains( name ) )
            qDebug() << "Installer:" << name << "found on disk but not marked installed (reinstall will replace it)";
        else
            qDebug() << "Installer: WARNING: unknown component set directory" << name;
    }
}

void Installer::pruneInfoCache()
{
    QDir infoDir( m_compsDir.filePath( ".info" ) );
    if( !infoDir.exists() ) return;

    for( const QFileInfo& fi : infoDir.entryInfoList( QDir::Files ) )
    {
        const QString fileName = fi.fileName();
        if( !fileName.endsWith( ".txt" ) ) continue;

        int dash = fileName.lastIndexOf( '-' );
        if( dash < 1 ) continue;

        QString name = fileName.left( dash );
        int64_t version = fileName.mid( dash+1, fileName.length()-dash-1-4 ).toLongLong();

        int64_t installed = m_installed.value( name, 0 );
        InstallItem* item = m_items.value( name );
        int64_t latest = item ? item->m_versionNext : 0;

        // Keep the installed baseline (used by update diffs) and the latest.
        if( ( installed && version == installed ) || ( latest && version == latest ) ) continue;

        if( QFile::remove( fi.absoluteFilePath() ) )
            qDebug() << "Installer: removed stale info cache" << fileName;
    }
}

QVector<Installer::SetItemInfo> Installer::localSetContents( const QString& name ) const
{
    QVector<SetItemInfo> items;
    if( !isValidItemName( name ) ) return items;

    QDir compSetDir = m_compsDir;
    if( !compSetDir.cd( name ) ) return items;

    QStringList xmlList = compSetDir.entryList( QStringList() << "*.xml", QDir::Files, QDir::Name );

    for( const QString& xmlName : xmlList )
    {
        QFile file( compSetDir.filePath( xmlName ) );
        if( !file.open( QFile::ReadOnly | QFile::Text ) ) continue;

        QXmlStreamReader reader( &file );
        QString category;
        while( !reader.atEnd() )
        {
            if( reader.readNext() != QXmlStreamReader::StartElement ) continue;

            if( reader.name() == "itemset" )
            {
                category = reader.attributes().value( "category" ).toString().trimmed();
            }
            else if( reader.name() == "item" )
            {
                SetItemInfo item;
                item.name = reader.attributes().value( "name" ).toString().trimmed();
                item.category = category;
                item.info = reader.attributes().value( "info" ).toString().trimmed();
                addSetItem( items, item );
            }
        }
    }
    return items;
}

// Manifest format (generated server-side from each set's XML):
//   #<name>;<version>          header, must match the requested set/version
//   Author: <author>           optional metadata (until the first category)
//   Home: <url>
//   Description: <text>        description lines may continue on following lines
//   ><category>                 items below belong to this category
//   <item name><TAB><item info> info may be empty
bool Installer::parseSetInfoData( const QString& text, const QString& expectedName,
                                  int64_t expectedVersion, SetInfoData& out )
{
    out = SetInfoData();

    QStringList lines = text.split( "\n" );
    bool headerDone = false;
    bool itemsStarted = false;
    QString category;

    for( QString line : lines )
    {
        line = line.trimmed();
        if( line.isEmpty() ) continue;

        if( !headerDone )
        {
            if( !line.startsWith( "#" ) ) return false;

            QStringList fields = line.mid(1).split( ";" );
            if( fields.size() < 2 ) return false;

            out.name = fields.at(0).trimmed();
            out.version = fields.at(1).trimmed().toLongLong();
            if( out.name.isEmpty() || out.version == 0 ) return false;
            if( !expectedName.isEmpty() && out.name != expectedName ) return false;
            if( expectedVersion != 0 && out.version != expectedVersion ) return false;

            headerDone = true;
            continue;
        }

        if( line.startsWith( ">" ) )
        {
            category = line.mid(1).trimmed();
            itemsStarted = true;
            continue;
        }

        if( !itemsStarted && line.startsWith( "Author:" ) )
        {
            out.author = line.mid(7).trimmed();
            continue;
        }
        if( !itemsStarted && line.startsWith( "Home:" ) )
        {
            out.home = line.mid(5).trimmed();
            continue;
        }
        if( !itemsStarted && line.startsWith( "Description:" ) )
        {
            out.description = line.mid(12).trimmed();
            continue;
        }
        if( !itemsStarted && !out.description.isEmpty() )
        {
            out.description += "\n" + line;
            continue;
        }

        SetItemInfo item;
        int tab = line.indexOf( '\t' );
        if( tab >= 0 )
        {
            item.name = line.left( tab ).trimmed();
            item.info = line.mid( tab + 1 ).trimmed();
        }
        else item.name = line;
        item.category = category;
        addSetItem( out.items, item );
    }
    return headerDone;
}

bool Installer::cachedSetInfo( const QString& name, int64_t version, SetInfoData& out )
{
    if( !isValidItemName( name ) || version == 0 ) return false;

    const QString key = name + "@" + QString::number( version );

    if( m_infoCache.contains( key ) )
    {
        out = m_infoCache.value( key );
        return true;
    }

    const QString cacheFile = m_compsDir.filePath( ".info/" + name + "-" + QString::number(version) + ".txt" );
    if( QFile::exists( cacheFile )
        && parseSetInfoData( fileToString( cacheFile, "Installer::cachedSetInfo" ), name, version, out ) )
    {
        m_infoCache.insert( key, out );
        return true;
    }
    return false;
}

void Installer::fetchSetInfo( const QString& name, int64_t version,
                              const std::function<void( bool, const SetInfoData& )>& callback )
{
    if( !isValidItemName( name ) || version == 0 )
    {
        callback( false, SetInfoData() );
        return;
    }

    const QString key = name + "@" + QString::number( version );
    const QString cacheFile = m_compsDir.filePath( ".info/" + name + "-" + QString::number(version) + ".txt" );

    SetInfoData cached;
    if( cachedSetInfo( name, version, cached ) )
    {
        callback( true, cached );
        return;
    }

    if( m_infoPending.contains( key ) )
    {
        m_infoPending[key].append( callback );
        return;
    }
    m_infoPending.insert( key, QList<std::function<void( bool, const SetInfoData& )>>() << callback );

    QString url = m_compsUrl + "dloadset.php?file=info/" + QUrl::toPercentEncoding( name + ".txt" );
    QNetworkRequest request( url );
    request.setAttribute( QNetworkRequest::RedirectPolicyAttribute
                        , QNetworkRequest::NoLessSafeRedirectPolicy );
    request.setTransferTimeout( 10000 );

    QNetworkReply* reply = m_manager.get( request );

    QObject::connect( reply, &QNetworkReply::finished, this,
                     [=](){
        QList<std::function<void( bool, const SetInfoData& )>> callbacks = m_infoPending.take( key );

        SetInfoData data;
        bool ok = reply->error() == QNetworkReply::NoError && httpStatusOk( reply );
        QString text;
        if( ok )
        {
            text = QString::fromUtf8( reply->readAll() );
            ok = parseSetInfoData( text, name, version, data );
        }
        reply->deleteLater();

        if( !ok )
        {
            qDebug() << "Installer::fetchSetInfo ERROR loading info for" << name;
            for( auto& cb : callbacks ) cb( false, SetInfoData() );
            return;
        }

        m_infoCache.insert( key, data );

        m_compsDir.mkpath( ".info" );
        QFile file( cacheFile );
        if( file.open( QIODevice::WriteOnly | QIODevice::Text ) )
        {
            file.write( text.toUtf8() );
            file.close();
        }

        for( auto& cb : callbacks ) cb( true, data );
    } );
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

void Installer::removeInstalledSet( const QString& itemName )
{
    QDir compSetDir = m_compsDir;
    if( !itemName.isEmpty() && compSetDir.cd( itemName ) )
    {
        FileBrowser::self()->releaseDir( compSetDir.absolutePath() );
        compSetDir.removeRecursively();
    }
    m_installed.remove( itemName );
}

bool Installer::unInstallItem( QString itemName )
{
    if( !isValidItemName( itemName ) ) { m_installed.remove( itemName ); writeSettings(); return true; }

    // Installed sets that (transitively) depend on this one would be left
    // orphaned if it is removed, so offer to uninstall them together.
    QStringList dependents;
    {
        QSet<QString> visited;
        visited.insert( itemName );
        QStringList queue;
        queue.append( itemName );
        while( !queue.isEmpty() )
        {
            QString current = queue.takeFirst();
            for( InstallItem* item : m_items )
            {
                if( item->m_depends != current ) continue;
                if( !m_installed.contains( item->m_name ) ) continue;
                if( visited.contains( item->m_name ) ) continue;
                visited.insert( item->m_name );
                dependents.append( item->m_name );
                queue.append( item->m_name );
            }
        }
    }

    if( !dependents.isEmpty() )
    {
        QMessageBox msg( QMessageBox::Question, tr( "Uninstall component set" ),
                         tr( "The following installed component sets depend on '%1':\n\n%2\n\n"
                             "Uninstall them as well?" ).arg( itemName, dependents.join( "\n" ) ),
                         QMessageBox::NoButton, this );
        QPushButton* uninstallAll = msg.addButton( tr( "Uninstall all" ), QMessageBox::AcceptRole );
        msg.addButton( tr( "Cancel" ), QMessageBox::RejectRole );

        msg.exec();
        if( msg.clickedButton() != uninstallAll ) return false;
    }

    // Deepest dependents first (reverse of the discovery order).
    for( int i = dependents.size() - 1; i >= 0; --i )
    {
        removeInstalledSet( dependents.at(i) );

        InstallItem* dependent = m_items.value( dependents.at(i) );
        if( dependent )
        {
            dependent->m_version = 0;
            dependent->setButtonState( InstallItem::bInstall );
            if( dependent->m_infoWidget ) dependent->infoClicked();
        }
    }

    removeInstalledSet( itemName );
    writeSettings();

    ComponentList::self()->createList();
    FileWidget::self()->updateExamples();
    return true;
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
    QStringList pluginErrors;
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
                if( QDir(targetPath).exists() ) FileBrowser::self()->releaseDir( targetPath );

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

                // Cache this version's manifest now, so a future update
                // can diff against it without needing the local XML
                // (plugin sets ship no XML on disk).
                fetchSetInfo( itemName, installingItem->m_versionNext,
                              []( bool, const SetInfoData& ){} );

                installingItem->updated();
                qDebug() << itemName <<"Installed";

                ComponentList::self()->createList(); // Loads the set plugins
                FileWidget::self()->updateExamples();

                pluginErrors = PluginManager::self()->loadErrors( QDir( targetPath ) );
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

    if( !pluginErrors.isEmpty() ) // Files are installed, but components will not be available
    {
        QMessageBox msg( QMessageBox::Warning, tr("Plugin not loaded"),
                         tr("Component set '%1' was installed, but its plugin could not be loaded, "
                            "so its components will not be available.\n\n"
                            "The plugin may have been built for a different SimulIDE version.").arg( itemName ),
                         QMessageBox::Ok, this );
        msg.setDetailedText( pluginErrors.join( "\n" ) );
        msg.exec();
    }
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


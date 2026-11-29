/***************************************************************************
 *   Copyright (C) 2026 by ElectronicWings                                 *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

/*   Modified 2026 by Santiago González                                    *
 *   santigoro@gmail.com                                                   *
 *                                                                         */

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QHeaderView>
#include <QToolButton>
#include <QLabel>
#include <QLineEdit>
#include <QInputDialog>
#include <QStyle>
#include <QSizePolicy>
#include <QIcon>
#include <QTimer>
#include <QFileDialog>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QMenu>
#include <QAction>
#include <QMimeData>
#include <QUrl>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QDebug>

#include <algorithm>

#include "simulator.h"
#include "circuit.h"
#include "circuitwidget.h"
#include "mainwindow.h"
#include "sdexplorer.h"
#include "sdcard.h"
#include "thememanager.h"

namespace {

QString sizeText( quint32 bytes )
{
    if( bytes < 1024 )              return QString::number( bytes )+" B";
    if( bytes < 1024*1024 )         return QString::number( bytes/1024.0, 'f', 1 )+" KB";
    return QString::number( bytes/(1024.0*1024.0), 'f', 1 )+" MB";
}

QToolButton* makeButton( QWidget* parent, const QIcon& icon, QString tip )
{
    QToolButton* b = new QToolButton( parent );
    b->setIcon( icon );
    b->setToolTip( tip );
    b->setAutoRaise( true );
    // Keep the button at its own height when the widget is resized vertically.
    b->setSizePolicy( QSizePolicy::Preferred, QSizePolicy::Fixed );
    return b;
}

} // namespace

SdExplorer::SdExplorer( QFile* diskImage, QWidget* parent )
          : QDialog( parent )
{
    m_diskImage = diskImage;

    // Same window style as PropDialog. Being a QDialog with a parent, Qt centers
    // it over the circuit window on first show, which a plain window does not.
    setWindowFlags( Qt::Window | Qt::WindowTitleHint | Qt::Tool
                  | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint );

    QVBoxLayout* root = new QVBoxLayout( this );
    root->setContentsMargins( 0, 0, 0, 0 );
    root->setSpacing( 3 );

    // --- path row: where we are, and the buttons that act on it -------------
    QHBoxLayout* bar = new QHBoxLayout();
    bar->setContentsMargins( 0, 0, 0, 0 );
    bar->setSpacing( 2 );

    m_upButton = makeButton( this, ThemeManager::self()->icon(":/cdup.png"), tr("Up one folder") );
    bar->addWidget( m_upButton );

    m_pathLabel = new QLabel( "/", this );
    m_pathLabel->setTextInteractionFlags( Qt::TextSelectableByMouse );
    m_pathLabel->setSizePolicy( QSizePolicy::Preferred, QSizePolicy::Fixed );
    bar->addWidget( m_pathLabel, 1 );

    ThemeManager* theme = ThemeManager::self();
    m_newDirButton   = makeButton( this, theme->icon(":/new.svg"),    tr("New folder") );
    m_uploadButton   = makeButton( this, theme->icon(":/load.svg"),   tr("Add files here") );
    m_refreshButton  = makeButton( this, theme->icon(":/reload.svg"), tr("Refresh") );
    bar->addWidget( m_newDirButton );
    bar->addWidget( m_uploadButton );
    bar->addWidget( m_refreshButton );
    root->addLayout( bar, 0 );      // fixed height: no stretch, takes only what it needs

    // --- listing ------------------------------------------------------------
    m_list = new QTreeWidget( this );
    m_list->setColumnCount( 2 );
    m_list->setHeaderLabels( { tr("Name"), tr("Size") } );
    m_list->setRootIsDecorated( false );
    m_list->setUniformRowHeights( true );
    m_list->setSelectionMode( QAbstractItemView::SingleSelection );
    m_list->setEditTriggers( QAbstractItemView::NoEditTriggers );
    m_list->header()->setStretchLastSection( false );
    m_list->header()->setSectionResizeMode( 0, QHeaderView::Stretch );
    m_list->header()->setSectionResizeMode( 1, QHeaderView::ResizeToContents );
    m_list->setMinimumHeight( 120 );
    root->addWidget( m_list, 1 );   // the list takes all the extra height

    connect( m_list, &QTreeWidget::itemActivated    , this, &SdExplorer::onItemActivated );
    connect( m_list, &QTreeWidget::itemDoubleClicked, this, &SdExplorer::onItemActivated );

    connect( m_upButton      , &QToolButton::clicked, this, &SdExplorer::goUp );
    connect( m_newDirButton  , &QToolButton::clicked, this, &SdExplorer::newFolder );
    connect( m_uploadButton  , &QToolButton::clicked, this, &SdExplorer::uploadHere );
    connect( m_refreshButton , &QToolButton::clicked, this, &SdExplorer::refresh );

    // A running sketch writes to the card at its own pace and nothing tells us
    // when: poll while this widget is on screen. refresh() redraws only when
    // the listing actually changed, so this is invisible when idle.
    m_shownHasCard = false;
    m_drawn        = false;
    m_poll = new QTimer( this );
    m_poll->setInterval( 1000 );
    connect( m_poll, &QTimer::timeout, this, &SdExplorer::refresh );

    // Drops. The list's viewport would otherwise swallow the drag events, so
    // they are forwarded to this widget from its event filter.
    setAcceptDrops( true );
    m_list->viewport()->installEventFilter( this );

    // Right-click menu on the list: handled from the viewport's mouse press (see
    // eventFilter), where the position matches what is drawn under the pointer.

    refresh();
}

SdExplorer::~SdExplorer()
{
    // The poll timer is a child object, so Qt deletes it with this widget — but
    // stop it first: a timeout already queued must not reach refresh() while
    // the widget is being torn down, and refresh() touches the card.
    if( m_poll ) m_poll->stop();
}

void SdExplorer::cardGone()
{
    // The image is about to be closed and deleted by the card: forget it so
    // nothing in this window touches it again, then close the window.
    // With WA_DeleteOnClose the widget is deleted after this returns.
    m_diskImage = nullptr;
    if( m_poll ) m_poll->stop();
    close();
}

void SdExplorer::showEvent( QShowEvent* event )
{
    QDialog::showEvent( event );

    refresh();          // the dialog was only hidden, so this may be stale
    m_poll->start();
}

void SdExplorer::hideEvent( QHideEvent* event )
{
    QDialog::hideEvent( event );
    m_poll->stop();     // nothing to see: don't read the card in the background
}

bool SdExplorer::canDrop( const QMimeData* data ) const
{
    if( !m_diskImage || !data || !data->hasUrls() ) return false;

    for( const QUrl& url : data->urls() )
        if( url.isLocalFile() ) return true;
    return false;
}

void SdExplorer::dragEnterEvent( QDragEnterEvent* event )
{
    if( canDrop( event->mimeData() ) ) event->acceptProposedAction();
    else                               event->ignore();
}

void SdExplorer::dragMoveEvent( QDragMoveEvent* event )
{
    if( canDrop( event->mimeData() ) ) event->acceptProposedAction();
    else                               event->ignore();
}

bool SdExplorer::eventFilter( QObject* obj, QEvent* event )
{
    if( obj == m_list->viewport() )
    {
        switch( event->type() ){
            case QEvent::DragEnter:
            case QEvent::DragMove:
            case QEvent::Drop:
                // Hand the event to this widget's own handlers.
                return QCoreApplication::sendEvent( this, event );
            case QEvent::MouseButtonPress: {
                QMouseEvent* me = static_cast<QMouseEvent*>( event );
                if( me->button() == Qt::RightButton ){
                    listContextMenu( me->pos() );
                    return true;        // consumed: no tree selection change
                }
                break;
            }
            default: break;
        }
    }
    return QDialog::eventFilter( obj, event );
}

void SdExplorer::dropEvent( QDropEvent* event )
{
    if( !canDrop( event->mimeData() ) ){
        event->ignore();
        return;
    }
    event->acceptProposedAction();

    // Writing to the card needs the circuit off, as for every other change.
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();
    m_diskImage->flush();

    QStringList failed;
    for( const QUrl& url : event->mimeData()->urls() )
        if( url.isLocalFile() ) copyToCard( url.toLocalFile(), m_path, failed );

    m_diskImage->flush();
    refresh();

    if( !failed.isEmpty() )
        QMessageBox::warning( this, tr("Copy to SD card"),
                              tr("Some items could not be copied:")+"\n\n"+failed.join( "\n" ) );
}

// Copies one local file or folder into cardDir. Folders are copied
// recursively: an existing folder of the same name is reused and merged into,
// and an existing file of the same name is replaced. Problems are appended to
// failed, and the copy carries on with the remaining items.
void SdExplorer::copyToCard( const QString& localPath, const QString& cardDir, QStringList& failed )
{
    const QFileInfo info( localPath );
    const QString name = info.fileName();
    if( name.isEmpty() ) return;

    if( info.isDir() )
    {
        bool exists = false;
        bool isFolder = false;
        for( const SdFat::DirEntry& entry : listCardDir( cardDir ) )
            if( entry.name == name ){ exists = true; isFolder = entry.isDir; break; }

        if( exists && !isFolder ){
            failed << localPath+": a file with that name already exists";
            return;
        }
        if( !exists ){
            QString error;
            if( !SdFat::makeDir( m_diskImage, cardDir, name, &error ) ){
                failed << localPath+": "+error;
                return;
            }
        }

        const QString target = cardDir.isEmpty() ? name : cardDir+"/"+name;
        const QFileInfoList children = QDir( localPath ).entryInfoList(
                QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks );
        for( const QFileInfo& child : children )
            copyToCard( child.absoluteFilePath(), target, failed );
        return;
    }

    if( !info.isFile() ) return;            // sockets, devices, ...: nothing to copy

    QFile src( localPath );
    if( !src.open( QIODevice::ReadOnly ) ){
        failed << localPath+": cannot be read";
        return;
    }
    QString error;
    if( !SdFat::addFile( m_diskImage, cardDir, name, src.readAll(), &error ) )
        failed << localPath+": "+error;
}

void SdExplorer::refresh()
{
    const bool hasCard = m_diskImage != nullptr;

    QVector<SdFat::DirEntry> entries;
    if( hasCard )
    {
        bool ok = false;
        entries = listCardDir( m_path, &ok );

        // The folder can vanish under us: a sketch deleted it, or the card was
        // reformatted while this window stayed open. Fall back to the root.
        if( !ok && !m_path.isEmpty() ){
            m_path.clear();
            entries = listCardDir( m_path, &ok );
        }
        std::sort( entries.begin(), entries.end(),      // sort before caching,
            []( const SdFat::DirEntry& a, const SdFat::DirEntry& b )
            {                                           // so the cache and the
                if( a.isDir != b.isDir ) return a.isDir;   // folders first
                return a.name.compare( b.name, Qt::CaseInsensitive ) < 0;
            });                                         // view always agree
    }

    // Polling must not disturb the user: when nothing changed, leave the tree
    // exactly as it is — rebuilding it would drop the selection and scroll position once a second.
    if( m_drawn && hasCard == m_shownHasCard && m_path == m_shownPath && entries == m_shown ) return;

    m_shownHasCard = hasCard;
    m_shownPath    = m_path;
    m_shown        = entries;
    m_drawn        = true;

    const QString wasSelected = selectedName();   // keep it across the rebuild

    // Rebuild without painting in between, then repaint the whole viewport.
    // Without the explicit update, rows of the previous folder could stay on
    // screen until the next resize (seen when entering an empty folder).
    m_list->setUpdatesEnabled( false );
    m_list->clear();

    m_newDirButton->setEnabled( hasCard );
    m_uploadButton->setEnabled( hasCard );
    m_refreshButton->setEnabled( hasCard );

    if( !hasCard ){
        m_pathLabel->setText( tr("No card — format one or insert an .img file") );
        m_upButton->setEnabled( false );
        m_list->setUpdatesEnabled( true );
        m_list->viewport()->update();
        return;
    }

    m_pathLabel->setText( "/"+m_path );
    m_upButton->setEnabled( !m_path.isEmpty() );

    const QIcon dirIcon  = style()->standardIcon( QStyle::SP_DirIcon );
    const QIcon fileIcon = style()->standardIcon( QStyle::SP_FileIcon );

    for( const SdFat::DirEntry& entry : entries )
    {
        QTreeWidgetItem* item = new QTreeWidgetItem( m_list );
        item->setText( 0, entry.name );
        item->setIcon( 0, entry.isDir ? dirIcon : fileIcon );
        item->setText( 1, entry.isDir ? QString() : sizeText( entry.size ) );
        item->setTextAlignment( 1, Qt::AlignRight | Qt::AlignVCenter );
        item->setData( 0, Qt::UserRole, entry.isDir );

        if( entry.name == wasSelected ) m_list->setCurrentItem( item );
    }
    if( entries.isEmpty() )
    {
        QTreeWidgetItem* item = new QTreeWidgetItem( m_list );
        item->setText( 0, tr("(empty)") );
        item->setDisabled( true );
    }
    m_list->setUpdatesEnabled( true );
    m_list->viewport()->update();
}

QString SdExplorer::selectedName( bool* isDir )
{
    QTreeWidgetItem* item = m_list->currentItem();
    if( !item || item->isDisabled() ) return QString();
    if( isDir ) *isDir = item->data( 0, Qt::UserRole ).toBool();
    return item->text( 0 );
}

QString SdExplorer::childPath( const QString& name )
{
    return m_path.isEmpty() ? name : m_path+"/"+name;
}

void SdExplorer::onItemActivated( QTreeWidgetItem* item, int )
{
    if( !item || item->isDisabled() ) return;

    if( item->data( 0, Qt::UserRole ).toBool() ){   // folder: go in
        m_path = childPath( item->text( 0 ) );
        refresh();
    }
    else saveSelected();                        // file: hand it over
}

void SdExplorer::goUp()
{
    const int slash = m_path.lastIndexOf('/');
    m_path = (slash > 0) ? m_path.left( slash ) : QString();
    refresh();
}

void SdExplorer::newFolder()
{
    bool accepted = false;
    const QString name = QInputDialog::getText( this, tr("New Folder"), tr("Folder name:"),
                                                QLineEdit::Normal, "", &accepted );
    if( !accepted || name.isEmpty() ) return;

    if( makeFolder( m_path, name ) ) refresh();
}

void SdExplorer::uploadHere()
{
    // Writing the FAT under a running sketch would fight whatever it has
    // cached about the volume: power down first, like inserting a card does.
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    const QStringList files = QFileDialog::getOpenFileNames( MainWindow::self(),
                                                            tr("Add Files to SD Card"),
                                                            QFileInfo( Circuit::self()->getFilePath() ).absolutePath() );

    m_diskImage->flush();

    QStringList failed;

    for( const QString& path : files ) copyToCard( path, m_path, failed );

    if( !failed.isEmpty() )
        QMessageBox::warning( this, tr("Copy to SD card"), tr("Some items could not be copied:")+"\n\n"+failed.join( "\n" ) );

    m_diskImage->flush();
    refresh();
}

void SdExplorer::renameSelected()
{
    const QString oldName = selectedName();
    if( oldName.isEmpty() ) return;

    bool accepted = false;
    const QString newName = QInputDialog::getText( this, tr("Rename"), tr("New name:"),
                                                   QLineEdit::Normal, oldName, &accepted );
    if( !accepted || newName.isEmpty() || newName == oldName ) return;

    if( renameCardEntry( m_path, oldName, newName ) ) refresh();
}

void SdExplorer::listContextMenu( const QPoint& vpPos )
{
    // vpPos is in viewport coordinates, the same space itemAt() and painting use.
    QTreeWidgetItem* item = m_list->itemAt( vpPos );
    if( !item || item->isDisabled() || !m_diskImage ) return;

    m_list->setCurrentItem( item );     // the actions work on the selection

    ThemeManager* theme = ThemeManager::self();
    QMenu menu( this );
    QAction* saveAction   = menu.addAction( theme->icon(":/save.svg"),   tr("Save") );
    QAction* renameAction = menu.addAction( theme->icon(":/rename.svg"), tr("Rename") );
    menu.addSeparator();
    QAction* deleteAction = menu.addAction( theme->icon(":/remove.svg"), tr("Delete") );

    QAction* chosen = menu.exec( m_list->viewport()->mapToGlobal( vpPos ) );
    if( chosen == saveAction )        saveSelected();
    else if( chosen == renameAction ) renameSelected();
    else if( chosen == deleteAction ) deleteSelected();
}

void SdExplorer::deleteSelected()
{
    if( !m_diskImage ) return;

    bool isDir = false;
    const QString name = selectedName( &isDir );
    if( name.isEmpty() ) return;

    const QString question = isDir
        ? tr("Delete the folder \"%1\" and everything inside it?").arg( name )
        : tr("Delete the file \"%1\"?").arg( name );
    if( QMessageBox::question( this, tr("Delete from SD card"), question,
                               QMessageBox::Yes|QMessageBox::No, QMessageBox::No ) != QMessageBox::Yes )
        return;

    // Refresh even on failure: a folder may have been partly removed.
    removeCardEntry( m_path, name );
    refresh();
}

bool SdExplorer::removeCardEntry( QString dirPath, QString name )
{
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    m_diskImage->flush();

    QString error;
    const bool ok = SdFat::removeEntry( m_diskImage, dirPath, name, &error );
    m_diskImage->flush();

    if( !ok )
        QMessageBox::warning( this, tr("Delete from SD card"),
                              tr("Could not delete:")+"\n"+name+"\n"+error );
    return ok;
}

void SdExplorer::saveSelected()
{
    if( !m_diskImage ) return;

    bool isDir = false;
    const QString name = selectedName( &isDir );
    if( name.isEmpty() ) return;

    const QString cardPath   = childPath( name );
    const QString defaultDir = QFileInfo( Circuit::self()->getFilePath() ).absolutePath();

    // Read through a SECOND handle, as listCardDir does: a running sketch may
    // be reading the image through m_diskImage at this moment.
    m_diskImage->flush();
    QFile img( m_diskImage->fileName() );
    if( !img.open( QIODevice::ReadOnly ) ){
        QMessageBox::warning( this, tr("Save from SD card"), tr("Cannot open the card image.") );
        return;
    }

    if( isDir ){
        saveFolder( &img, cardPath, defaultDir );
        img.close();
        return;
    }

    bool ok = false;
    const QByteArray data = SdFat::readFile( &img, cardPath, &ok );
    img.close();
    if( !ok ){
        QMessageBox::warning( this, tr("Save from SD card"),
                              tr("Cannot read:")+"\n"+cardPath );
        return;
    }

    const QString dest = QFileDialog::getSaveFileName( this, tr("Save File From SD Card"),
                                                       defaultDir+"/"+name );
    if( dest.isEmpty() ) return;

    QFile out( dest );
    if( !out.open( QIODevice::WriteOnly | QIODevice::Truncate ) ){
        QMessageBox::warning( this, tr("Save from SD card"),
                              tr("Cannot write:")+"\n"+dest+"\n"+out.errorString() );
        return;
    }
    if( out.write( data ) != data.size() ){
        QMessageBox::warning( this, tr("Save from SD card"),
                              tr("Error writing:")+"\n"+dest+"\n"+out.errorString() );
    }
    out.close();
}

// Save a card folder to the PC. The user picks a parent folder; a folder with
// the card folder's name is created in it and filled recursively. Existing
// folders are merged into and existing files replaced, as drops do.
void SdExplorer::saveFolder( QIODevice* img, const QString& cardPath, const QString& parentDir )
{
    const QString name = QFileInfo( cardPath ).fileName();

    const QString dest = QFileDialog::getExistingDirectory( this, tr("Save Folder From SD Card"),
                                                            parentDir );
    if( dest.isEmpty() ) return;

    QStringList failed;
    copyFromCard( img, cardPath, QDir( dest ).filePath( name ), failed );

    if( !failed.isEmpty() )
        QMessageBox::warning( this, tr("Save from SD card"),
                              tr("Some items could not be saved:")+"\n\n"+failed.join( "\n" ) );
}

// Recursively copies one card folder into localPath, creating it if needed.
void SdExplorer::copyFromCard( QIODevice* img, const QString& cardPath, const QString& localPath,
                               QStringList& failed )
{
    if( !QDir().mkpath( localPath ) ){
        failed << localPath+": cannot create folder";
        return;
    }

    bool ok = false;
    const QVector<SdFat::DirEntry> entries = SdFat::listDir( img, cardPath, &ok );
    if( !ok ){
        failed << cardPath+": cannot read folder";
        return;
    }

    for( const SdFat::DirEntry& entry : entries )
    {
        const QString childCard  = cardPath.isEmpty() ? entry.name : cardPath+"/"+entry.name;
        const QString childLocal = QDir( localPath ).filePath( entry.name );

        if( entry.isDir ){
            copyFromCard( img, childCard, childLocal, failed );
            continue;
        }

        bool readOk = false;
        const QByteArray data = SdFat::readFile( img, childCard, &readOk );
        if( !readOk ){
            failed << childCard+": cannot be read";
            continue;
        }

        QFile out( childLocal );
        if( !out.open( QIODevice::WriteOnly | QIODevice::Truncate ) ||
            out.write( data ) != data.size() )
            failed << childLocal+": cannot be written";
        out.close();
    }
}

bool SdExplorer::makeFolder( QString dirPath, QString name )
{
    if( !m_diskImage ) return false;
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    m_diskImage->flush();

    QString error;
    if( !SdFat::makeDir( m_diskImage, dirPath, name, &error ) ){
        qDebug() << tr("Could not create") << name << error;
        return false;
    }
    m_diskImage->flush();
    return true;
}

QVector<SdFat::DirEntry> SdExplorer::listCardDir( QString dirPath, bool* ok )
{
    if( ok ) *ok = false;

    m_diskImage->flush();   // include whatever the sketch just wrote

    // Read through a SECOND handle. This runs while the simulation does — the
    // explorer polls — and readDataBlock() reads sequentially from
    // m_diskImage's file position across a multi-block transfer: seeking it
    // here would hand the sketch the wrong sector.
    QFile img( m_diskImage->fileName() );
    if( !img.open( QIODevice::ReadOnly ) ) return QVector<SdFat::DirEntry>();

    QVector<SdFat::DirEntry> list = SdFat::listDir( &img, dirPath, ok );
    img.close();

    return list;
}

bool SdExplorer::renameCardEntry( QString dirPath, QString oldName, QString newName )
{
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    m_diskImage->flush();

    QString error;
    if( !SdFat::renameEntry( m_diskImage, dirPath, oldName, newName, &error ) ){
        qDebug() << tr("Could not rename") << oldName << error ;
        return false;
    }
    m_diskImage->flush();
    return true;
}

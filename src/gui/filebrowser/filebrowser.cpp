/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QFileSystemModel>
#include <QDesktopServices>

#include "filebrowser.h"
#include "circuitwidget.h"
#include "mainwindow.h"
#include "circuit.h"
#include "filewidget.h"
#include "editorwindow.h"
#include "componentlist.h"
#include "thememanager.h"

FileBrowser* FileBrowser::m_pSelf = nullptr;

FileBrowser::FileBrowser( QWidget *parent ) 
           : QTreeView( parent )
{
    m_pSelf = this;
    m_showHidden = false;
    m_currentPath = QDir::rootPath();
    m_fileSystemModel = nullptr;

    createModel();
    setHeaderHidden( true );

    // No style sheet here: a hidden widget with a style sheet keeps the old palette on theme change
    QFont f = font();
    f.setPixelSize( int(11*MainWindow::self()->fontScale()) );
    setFont( f );
    setFrameShape( QFrame::NoFrame );

    setObjectName("FileBrowser");
}

FileBrowser::~FileBrowser() { }

void FileBrowser::createModel()
{
    QFileSystemModel* oldModel = m_fileSystemModel;

    m_fileSystemModel = new QFileSystemModel( this );
    m_fileSystemModel->setNameFilterDisables( false );
    m_fileSystemModel->setRootPath( QDir::rootPath() );

    setModel( m_fileSystemModel );
    setRootIndex( m_fileSystemModel->index( m_currentPath ) );

    hideColumn( 1 );
    hideColumn( 2 );
    hideColumn( 3 );

    delete oldModel;
}

// QFileSystemModel keeps watching all visited folders, and in Windows a watched
// folder can't be renamed or deleted. Only a new model drops all the watches.
void FileBrowser::releaseDir( QString dir )
{
    dir = QDir::cleanPath( dir );
    QString current = QDir::cleanPath( m_currentPath );

    if( current.compare( dir, Qt::CaseInsensitive ) == 0
     || current.startsWith( dir+"/", Qt::CaseInsensitive ) )
        m_currentPath = QFileInfo( dir ).absolutePath();

    createModel();
    setPath( m_currentPath );
}

void FileBrowser::cdUp()
{
    QModelIndex currentDir = m_fileSystemModel->index( m_currentPath );
    setPath( m_fileSystemModel->filePath( currentDir.parent() ) );
}

void FileBrowser::openInEditor()
{
    QString path = m_fileSystemModel->filePath( currentIndex() );
    EditorWindow::self()->loadFile( path );
}

void FileBrowser::openExternally()
{
    QString path = m_fileSystemModel->filePath( currentIndex() );
    bool success = QDesktopServices::openUrl(QUrl::fromLocalFile(path));

    if (!success) {
        qWarning("Failed to open the file externally.");
    }
}

void FileBrowser::openParentDirExternally()
{
    QString path = m_fileSystemModel->filePath( currentIndex() );
    QFileInfo fileInfo(path);
    path = fileInfo.absolutePath();
    bool success = QDesktopServices::openUrl(QUrl::fromLocalFile(path));

    if (!success) {
        qWarning("Failed to open the parent directory externally.");
    }
}

void FileBrowser::open()
{
    QString path = m_fileSystemModel->filePath( currentIndex() );
    if( path.isEmpty() ) return;
    
    if( m_fileSystemModel->isDir( currentIndex() ) ) setPath( path );
    else{
        if( path.endsWith(".sim2")
         || path.endsWith(".sim1")
         || path.endsWith(".simu") ) CircuitWidget::self()->loadCirc( path );
        else                         EditorWindow::self()->loadFile( path );
    }
}

void FileBrowser::setPath( QString path )
{
    m_currentPath = path;

    FileWidget::self()->setPath( path );
    QModelIndex index = m_fileSystemModel->index( path );
    
    if( path == QDir::rootPath() ) index = index.parent();
    setRootIndex( index );

    if( m_showHidden ) m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs | QDir::Hidden );
    else               m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs );
    m_fileSystemModel->setNameFilters({"*"});
    this->collapseAll();
}

void FileBrowser::addBookMark()
{
    QString filePath = m_fileSystemModel->filePath( currentIndex() );
    FileWidget::self()->addBookMark( filePath );
}

void FileBrowser::showHidden()
{
    m_showHidden = !m_showHidden;
    if( m_showHidden ) m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs | QDir::Hidden );
    else               m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs );
}

void FileBrowser::searchFiles( QString filter )
{
    if( filter.isEmpty() )
    {
        if( m_showHidden ) m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs | QDir::Hidden );
        else               m_fileSystemModel->setFilter( QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs );
        m_fileSystemModel->setNameFilters({"*"});
        this->collapseAll();
    }else{
        this->expandAll();
        m_fileSystemModel->setNameFilters({filter});
        m_fileSystemModel->setFilter( QDir::NoDotAndDotDot | QDir::Files );
    }
}

void FileBrowser::mouseDoubleClickEvent( QMouseEvent* event )
{
    event->accept();
    open();
}

void FileBrowser::contextMenuEvent( QContextMenuEvent* event )
{
    QTreeView::contextMenuEvent( event );

    if( !event->isAccepted() )
    {
        event->accept();
        QPoint eventPos = event->globalPos();
        QMenu menu;
        
        if( m_fileSystemModel->isDir( currentIndex()) )
        {
            QAction* addBookMarkAction = menu.addAction(ThemeManager::self()->icon(":/setroot.png"),tr("Add Bookmark"));
            connect( addBookMarkAction, SIGNAL( triggered()), 
                     this,              SLOT(   addBookMark() ), Qt::UniqueConnection );
                     
            menu.addSeparator();
        }else{
            QAction* openWithEditor = menu.addAction(ThemeManager::self()->icon(":/open.svg"),tr("Open in editor"));
            connect( openWithEditor, SIGNAL( triggered()), 
                     this,           SLOT(   openInEditor()), Qt::UniqueConnection );
                     
            menu.addSeparator();
        }
        QAction* openExternally = menu.addAction(ThemeManager::self()->icon(":/open.svg"),tr("Open externally"));
        connect( openExternally, SIGNAL( triggered()),
                 this,           SLOT(   openExternally()), Qt::UniqueConnection );
        QAction* openParentDirExternally = menu.addAction(ThemeManager::self()->icon(":/open.svg"),tr("Open Parent Dir externally"));
        connect( openParentDirExternally, SIGNAL( triggered()),
                 this,           SLOT(   openParentDirExternally()), Qt::UniqueConnection );
        menu.addSeparator();
        QAction* showHidden = menu.addAction( tr("Show Hidden"));
        showHidden->setCheckable( true );
        showHidden->setChecked( m_showHidden );
        connect( showHidden, SIGNAL( triggered()), 
                 this,       SLOT(   showHidden()), Qt::UniqueConnection );
        menu.exec( eventPos );
}   }

void FileBrowser::keyPressEvent( QKeyEvent *event )
{
    bool isEnter = ((event->key() == Qt::Key_Enter) || (event->key() == Qt::Key_Return));
    if( isEnter ) open();
}

#include  "moc_filebrowser.cpp"

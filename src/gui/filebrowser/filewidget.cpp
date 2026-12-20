/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QVBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QMenu>
#include <QSettings>
#include <QContextMenuEvent>

#include "filewidget.h"
#include "mainwindow.h"
#include "thememanager.h"

FileWidget* FileWidget::m_pSelf = nullptr;

FileWidget::FileWidget( QWidget* parent )
          : QSplitter( parent )
{
    m_pSelf = this;
    m_blocked = false;
    
    this->setOrientation( Qt::Vertical );
    
    m_bookmarks = new QListWidget( this );
    this->addWidget( m_bookmarks );

    QWidget* pathWidget = new QWidget( this );
    QHBoxLayout* hLayout = new QHBoxLayout( pathWidget );
    hLayout->setContentsMargins(0,0,0,0);
    m_cdUpButton = new QPushButton( this );
    m_cdUpButton->setToolTip( tr("cd Up") );
    hLayout->addWidget( m_cdUpButton );
    m_path = new QLineEdit( this );
    hLayout->addWidget( m_path );
    pathWidget->setFixedHeight( 24 );
    this->addWidget( pathWidget );

    /*m_searchFiles = new QLineEdit( this );
    m_searchFiles->setPlaceholderText( tr( "Search Files (Doesn't work)" ));
    m_searchFiles->setFixedHeight( 24 );
    this->addWidget( m_searchFiles );*/
    
    m_fileBrowser = new FileBrowser( this );
    m_fileBrowser->setPath( QDir::rootPath() );
    this->addWidget( m_fileBrowser );

    QSettings* settings = MainWindow::self()->settings();
    QDir setDir( settings->fileName() );
    setDir.cdUp( );
    QString settingsDir = setDir.absolutePath() ;
    
    addEntry("FileSystem", QDir::rootPath() );
    addEntry("Home",       QDir::homePath() );
    //addEntry("Examples",   MainWindow::self()->getFilePath("examples") );
    //addEntry("Data",       MainWindow::self()->getFilePath("data") );
    addEntry("User Data",  MainWindow::self()->userPath() );
    addEntry("Settings",   settingsDir );
    addEntry("Last Project", NULL, true );

    connect( m_bookmarks, SIGNAL( itemClicked( QListWidgetItem* )), 
             this,        SLOT(   itemClicked( QListWidgetItem* )), Qt::UniqueConnection);
             
    //connect( m_searchFiles, SIGNAL( editingFinished() ),
    //         this,          SLOT( searchChanged() ), Qt::UniqueConnection);

    connect( m_cdUpButton,  SIGNAL( released() ),
             m_fileBrowser, SLOT( cdUp() ), Qt::UniqueConnection);
             
    connect( m_path, SIGNAL( editingFinished() ),
             this,   SLOT(  pathChanged() ), Qt::UniqueConnection);
             
    int size = settings->beginReadArray("bookmarks");
    
    for( int i=0; i<size; i++ ) 
    {
        settings->setArrayIndex(i);
        addBookMark( settings->value("path").toString() );
    }
    settings->endArray();

    this->setSizes( {100, 10, 300} );

    ThemeManager::self()->onThemeChange( this, [this](){
        m_cdUpButton->setIcon( ThemeManager::self()->icon(":/cdup.png") );
        for( int i=0; i<m_bookmarks->count(); ++i )
            m_bookmarks->item( i )->setIcon( ThemeManager::self()->icon(":/open.svg") );
    });
}
FileWidget::~FileWidget(){}

void FileWidget::writeSettings()
{
    QSettings* settings = MainWindow::self()->settings();
    settings->beginWriteArray("bookmarks");
    
    for( int i=0; i<m_bookmarkList.size(); i++ ) 
    {
        settings->setArrayIndex(i);
        settings->setValue("path", m_bookmarkList.at(i) );
    }
    settings->endArray(); 
    
    while( m_bookmarks->count() ) delete m_bookmarks->takeItem( 0 );
}

void FileWidget::addEntry( QString name, QString path, bool force )
{
    if( !force && !QDir( path ).exists() ) return;

    QListWidgetItem* item = new QListWidgetItem( name, m_bookmarks, 0 );
    item->setData( 4, path );
    
    QFont font;
    font.setPixelSize( 11*MainWindow::self()->fontScale() );
    font.setWeight( QFont::DemiBold );
    item->setFont( font );
    item->setIcon( ThemeManager::self()->icon(":/open.svg") );
}

void FileWidget::addBookMark( QString path )
{
    QDir dir = QDir( path );
    QString dirPath = dir.absolutePath();
    QString name    = dir.dirName()+" ("+dirPath+")";

    if( !m_bookmarkList.contains( dirPath ) )
    {
        m_bookmarkList.append( dirPath );
        addEntry( name, dirPath );
}   }

void FileWidget::remBookMark()
{
    QListWidgetItem* item =  m_bookmarks->takeItem( m_bookmarks->currentRow() );
    m_bookmarkList.removeOne( item->data( 4 ).toString() );
    delete item;
}

void FileWidget::itemClicked( QListWidgetItem* item  )
{
    QString path = NULL;
    if ( item->text().compare("Last Project") == 0 ) {
        QSettings* settings = MainWindow::self()->settings();
        QFileInfo fileInfo(settings->value("lastCircDir").toString());
        path = fileInfo.absolutePath();
    } else {
        path = item->data( 4 ).toString();
    }
    m_fileBrowser->setPath( path );
}

void FileWidget::searchChanged()
{
    //QString filter = m_searchFiles->text();
    //m_fileBrowser->searchFiles( filter );
}

void FileWidget::setPath( QString path )
{
    m_blocked = true;
    m_path->setText( path );
    m_blocked = false;
}

void FileWidget::pathChanged()
{
    if( m_blocked ) return;        // Avoid circular call with setPath()
    
    QString path = m_path->text();
    m_fileBrowser->setPath( path );
}

void FileWidget::contextMenuEvent( QContextMenuEvent* event )
{
    QListWidgetItem* item =  m_bookmarks->currentItem();
    if( !item ) return;
    
    if( m_bookmarkList.contains( item->data( 4 ).toString() ) )
    {
        QPoint eventPos = event->globalPos();
        QMenu menu;

        QAction* remBookMarkAction = menu.addAction(ThemeManager::self()->icon(":/remove.svg"),tr("Remove Bookmark"));
        connect( remBookMarkAction, SIGNAL( triggered()), 
                 this,              SLOT(   remBookMark() ) );
                 
        menu.exec( eventPos );
}   }

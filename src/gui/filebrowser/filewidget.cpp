/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QVBoxLayout>
#include <QTreeWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QMenu>
#include <QSettings>
#include <QContextMenuEvent>

#include "filewidget.h"
#include "mainwindow.h"
#include "installer.h"
#include "thememanager.h"

FileWidget* FileWidget::m_pSelf = nullptr;

FileWidget::FileWidget( QWidget* parent )
          : QSplitter( parent )
{
    m_pSelf = this;
    m_blocked = false;
    
    this->setOrientation( Qt::Vertical );
    
    m_bookmarks = new QTreeWidget( this );
    m_bookmarks->setColumnCount( 1 );
    m_bookmarks->setHeaderHidden( true );
    m_bookmarks->setExpandsOnDoubleClick( false ); // Single click already expands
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
    //addEntry("Data",       MainWindow::self()->getFilePath("data") );
    addEntry("User Data",  MainWindow::self()->userPath() );
    addEntry("Settings",   settingsDir );
    addEntry("Last Project", NULL, true );

    m_examples = addEntry("Examples", "", true );
    updateExamples();

    connect( m_bookmarks, SIGNAL( itemClicked( QTreeWidgetItem*, int )),
             this,        SLOT(   itemClicked( QTreeWidgetItem*, int )), Qt::UniqueConnection);
             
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
        for( QTreeWidgetItemIterator it( m_bookmarks ); *it; ++it )
            (*it)->setIcon( 0, ThemeManager::self()->icon(":/open.svg") );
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
    
    m_examples = nullptr;
    m_bookmarks->clear();
}

QTreeWidgetItem* FileWidget::addEntry( QString name, QString path, bool force, QTreeWidgetItem* parent )
{
    if( !force && !QDir( path ).exists() ) return nullptr;

    QTreeWidgetItem* item = parent ? new QTreeWidgetItem( parent ) : new QTreeWidgetItem( m_bookmarks );
    item->setText( 0, name );
    item->setData( 0, Qt::UserRole, path );
    
    QFont font;
    font.setPixelSize( 11*MainWindow::self()->fontScale() );
    font.setWeight( QFont::DemiBold );
    item->setFont( 0, font );
    item->setIcon( 0, ThemeManager::self()->icon(":/open.svg") );
    return item;
}

void FileWidget::updateExamples()
{
    if( !m_examples ) return;

    bool expanded = m_examples->isExpanded();
    qDeleteAll( m_examples->takeChildren() );

    const QMap<QString, QString> dirs = MainWindow::self()->installer()->exampleDirs();
    for( auto it = dirs.constBegin(); it != dirs.constEnd(); ++it )
        addEntry( it.key(), it.value(), false, m_examples );

    m_examples->setHidden( m_examples->childCount() == 0 );
    m_examples->setExpanded( expanded );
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
    QTreeWidgetItem* item = m_bookmarks->currentItem();
    if( !item || item == m_examples || item->parent() ) return;

    m_bookmarkList.removeOne( item->data( 0, Qt::UserRole ).toString() );
    delete item;
}

void FileWidget::itemClicked( QTreeWidgetItem* item, int )
{
    if( item == m_examples )
    {
        item->setExpanded( !item->isExpanded() );
        return;
    }
    QString path = NULL;
    if ( !item->parent() && item->text( 0 ).compare("Last Project") == 0 ) {
        QSettings* settings = MainWindow::self()->settings();
        QFileInfo fileInfo(settings->value("lastCircDir").toString());
        path = fileInfo.absolutePath();
    } else {
        path = item->data( 0, Qt::UserRole ).toString();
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
    QTreeWidgetItem* item = m_bookmarks->currentItem();
    if( !item || item == m_examples || item->parent() ) return;
    
    if( m_bookmarkList.contains( item->data( 0, Qt::UserRole ).toString() ) )
    {
        QPoint eventPos = event->globalPos();
        QMenu menu;

        QAction* remBookMarkAction = menu.addAction(ThemeManager::self()->icon(":/remove.svg"),tr("Remove Bookmark"));
        connect( remBookMarkAction, SIGNAL( triggered()), 
                 this,              SLOT(   remBookMark() ) );
                 
        menu.exec( eventPos );
}   }

/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QSplitter>

#include "filebrowser.h"

class QTreeWidget;
class QPushButton;
class QTreeWidgetItem;

class FileWidget : public QSplitter
{
    Q_OBJECT
    
    public:
        FileWidget( QWidget* parent );
        ~FileWidget();

 static FileWidget* self() { return m_pSelf; }

        void addBookMark( QString path );
        
        void setPath( QString path );
        
        void writeSettings();

        QTreeWidgetItem* addEntry( QString name, QString path, bool force = false, QTreeWidgetItem* parent = nullptr );

        void updateExamples(); // Show examples of installed component sets

    private slots:
        void itemClicked( QTreeWidgetItem* item, int );
        void remBookMark();
        void pathChanged();
        void searchChanged();

    protected:
        void contextMenuEvent( QContextMenuEvent* event );

    private:
 static FileWidget* m_pSelf;

        QStringList m_bookmarkList;
        
        FileBrowser* m_fileBrowser;
        QTreeWidget* m_bookmarks;
        QTreeWidgetItem* m_examples;
        //QLineEdit*   m_searchFiles;
        QPushButton* m_cdUpButton;
        QLineEdit*   m_path;

        bool m_blocked;
};

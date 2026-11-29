/***************************************************************************
 *   Copyright (C) 2026 by ElectronicWings                                 *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

/*   Modified 2026 by Santiago González                                    *
 *   santigoro@gmail.com                                                   *
 *                                                                         */

#pragma once

#include <QDialog>
#include <QVector>
#include <QStringList>

#include "sdfat.h"

//class SdCard;
class QTreeWidget;
class QTreeWidgetItem;
class QToolButton;
class QMimeData;
class QLabel;
class QTimer;
class QFile;

// A small file manager for the SD card.
//
// It holds no state of its own beyond the folder being viewed: everything is
// read from the card image on each refresh, so a sketch that just wrote files
// shows up as soon as the view is refreshed.
class SdExplorer : public QDialog
{
    Q_OBJECT

    public:
        SdExplorer( QFile* diskImage, QWidget* parent=nullptr );
        ~SdExplorer();

    public slots:
        // Re-read the current folder. Called on every update,
        // and by the card after asynchronous work (browser uploads).
        void refresh();

    public:
        // The card is being destroyed. ~CompBase() closes its properties dialog
        // with deleteLater(), so this widget outlives the component it belongs
        // to: without this the destructor below would call into freed memory.
        void cardGone();

    private slots:
        void onItemActivated( QTreeWidgetItem* item, int column );
        void listContextMenu( const QPoint& pos );
        void goUp();
        void newFolder();
        void uploadHere();
        void renameSelected();
        void saveSelected();
        void deleteSelected();

    protected:
        // The properties dialog is created once and only hidden when closed
        // (Component::slotProperties), so reopening it never rebuilds this
        // widget: refresh on show, or the user sees a stale listing.
        void showEvent( QShowEvent* event ) override;
        void hideEvent( QHideEvent* event ) override;

        // Files and folders dropped from the host file manager are copied
        // into the folder being shown.
        void dragEnterEvent( QDragEnterEvent* event ) override;
        void dragMoveEvent( QDragMoveEvent* event ) override;
        void dropEvent( QDropEvent* event ) override;
        bool eventFilter( QObject* obj, QEvent* event ) override;

    private:
        QString selectedName( bool* isDir=nullptr );
        QString childPath( const QString& name );

        bool renameCardEntry( QString dirPath, QString oldName, QString newName );
        bool removeCardEntry( QString dirPath, QString name );
        void saveFolder( QIODevice* img, const QString& cardPath, const QString& parentDir );
        void copyFromCard( QIODevice* img, const QString& cardPath, const QString& localPath,
                           QStringList& failed );
        bool makeFolder( QString dirPath, QString name );
        QVector<SdFat::DirEntry> listCardDir( QString dirPath, bool* ok=nullptr );

        bool canDrop( const QMimeData* data ) const;
        void copyToCard( const QString& localPath, const QString& cardDir, QStringList& failed );

        //SdCard* m_card;
        QFile* m_diskImage;
        QString m_path;          // folder being shown, "" = card root

        QLabel*      m_pathLabel;
        QTreeWidget* m_list;
        QToolButton* m_upButton;
        QToolButton* m_newDirButton;
        QToolButton* m_uploadButton;
        QToolButton* m_refreshButton;

        // Files appear while a sketch runs, so the view polls the card. What is
        // currently drawn is kept here: an unchanged listing must not rebuild
        // the tree, or polling would fight the user for the selection.
        QTimer* m_poll;
        QVector<SdFat::DirEntry> m_shown;
        QString m_shownPath;
        bool    m_shownHasCard;
        bool    m_drawn;
};

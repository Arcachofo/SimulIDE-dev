/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QWidget>
#include <QDir>
#include <QMap>
#include <QSet>
#include <QVector>
#include <QNetworkAccessManager>

#include <functional>

#include "ui_installer.h"

class InstallItem;
class QNetworkReply;
class QLockFile;

class Installer : public QWidget, private Ui::installer
{
    Q_OBJECT

    public:
        Installer( QWidget* parent );
        ~Installer();

        struct SetItemInfo{
            QString name;
            QString category;
            QString info;
        };

        struct SetInfoData{
            QString name;
            int64_t version = 0;
            QString author;
            QString home;
            QString description;
            QVector<SetItemInfo> items;
        };

        QVector<SetItemInfo> localSetContents( const QString& name ) const;

        bool cachedSetInfo( const QString& name, int64_t version, SetInfoData& out );

        void fetchSetInfo( const QString& name, int64_t version,
                           const std::function<void( bool, const SetInfoData& )>& callback );

        void checkForUpdates( QString url="" );

        void loadInstalled();

        QMap<QString, QString> exampleDirs() const; // Installed sets with examples: name, path

        void installItem( QString itemName );
        bool unInstallItem( QString itemName );

        void writeSettings();

    public slots:
        void on_updtButton_clicked();

    private:
        //void addItemInstaller( QString itemStr, int row );
        void showDownloadProgress( QNetworkReply* reply );
        void updtReady( QNetworkReply* reply );
        void itemDataReady( QNetworkReply* reply, InstallItem* installingItem );
        void loadList();
        void removeInstalledSet( const QString& itemName );

        // Startup reconciliation of the components folder with the installed settings.
        void reconcileInstalledSets();
        void reportOrphanSets();
        void pruneInfoCache();

        static bool parseSetInfoData( const QString& text, const QString& expectedName,
                                      int64_t expectedVersion, SetInfoData& out );

        bool m_changed;

        QDir m_compsDir;
        QString m_compsUrl;
        QString m_compsFile;

        QString m_osStr;

        QString m_nextItem;
        QSet<QString> m_downloading;

        QMap<QString, InstallItem*> m_items;
        QMap<QString, int64_t> m_installed;
        QMap<QString, SetInfoData> m_infoCache;
        QMap<QString, QList<std::function<void( bool, const SetInfoData& )>>> m_infoPending;

        QLockFile* m_cleanupLock;

        QNetworkAccessManager m_manager;
};

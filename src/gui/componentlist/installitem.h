/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QWidget>

#include "ui_installitem.h"

class Installer;
class InstallInfo;

class InstallItem : public QWidget, private Ui::installItem
{
    friend class Installer;

    public:
        InstallItem( Installer* parent , QString item );

        enum buttonState_t{
            bInstall=0,
            bUpdate,
            bUninstall
        };

        void setItem( QString itemStr );

        bool shouldUpdate( int64_t v );

        void updated();
        void setBusy( bool busy );

    private:
        void installClicked();
        void updateClicked();
        void infoClicked();
        QString infoStatusText() const;
        void setButtonState( buttonState_t state );
        void updateColors();
        void install();

        QString m_name;
        QString m_description;
        QString m_file;
        QString m_depends;
        QString m_author;
        int64_t m_version;
        int64_t m_versionNext;

        QString m_itemStr;

        buttonState_t m_buttonState;

        bool m_isHeader; // Category header, not an installable set

        Installer* m_Installer;

        InstallInfo* m_infoWidget;
};

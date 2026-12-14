/***************************************************************************
 *   Copyright (C) 2025 by santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QDialog>

#include "ui_installinfo.h"

class InstallItem;

class InstallInfo : public QDialog, private Ui::installInfo
{
    public:
        InstallInfo( InstallItem* parent );

        void setHeader( const QString& name, const QString& status,
                        const QString& description, const QString& author );

        void setBodyText( const QString& text );
};

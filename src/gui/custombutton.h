/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QToolButton>

class CustomButton : public QToolButton
{
    Q_OBJECT
    public:
        CustomButton( QWidget* parent=nullptr );

    private:
        virtual void paintEvent( QPaintEvent* ) override;
};

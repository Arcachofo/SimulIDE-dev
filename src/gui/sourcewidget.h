/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "dialwidget.h"

class CustomButton;

class SourceWidget : public DialWidget
{
    public:
        SourceWidget();
        ~SourceWidget();

        CustomButton* pushButton;
};

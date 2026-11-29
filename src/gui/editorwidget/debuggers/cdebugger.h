/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "basedebugger.h"

class cDebugger : public BaseDebugger
{
    public:
        cDebugger( CodeEditor* parent, OutPanelText* outPane );
        ~cDebugger();

    protected:
        virtual void preProcess() override;
};

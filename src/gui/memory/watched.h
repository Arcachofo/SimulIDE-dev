/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>

class DisplayArea;
class Watcher;

class Watched
{
    public:
        Watched();
        virtual ~Watched();

        virtual void command( QString c ){;}

        virtual double  getDblReg( QString reg ) { return 0; }
        virtual int     getIntReg( QString reg ) { return -1; }
        virtual QString getStrReg( QString reg ) { return ""; }

        Watcher* getWatcher() { return m_watcher; }
        void createWatcher( bool proxy=false );

    protected:

        DisplayArea* m_display; // Find a place for this

        Watcher* m_watcher;
};

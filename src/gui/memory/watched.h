/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>

class DisplayArea;
class Watcher;

class MAINMODULE_EXPORT Watched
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
        void setWatchedRegisters( QStringList regs );
        void addWatchedVariable( QString name, QString type, QString unit="" );
        void addWatchedRegister( QString name, QString type, QString unit="" );

    protected:

        DisplayArea* m_display; // Find a place for this

        Watcher* m_watcher;
};

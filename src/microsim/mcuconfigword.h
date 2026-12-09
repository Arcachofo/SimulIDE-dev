/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QHash>

class eMcu;

class MAINMODULE_EXPORT ConfigWord
{
        friend class McuCreator;
    public:
        ConfigWord( eMcu* mcu, QString name );
        ~ConfigWord();

        virtual bool setCfgWord( uint16_t addr, uint16_t data );
        uint16_t getCfgWord( uint16_t addr=0 );
        void addCfgWord( uint16_t addr, uint16_t value ){ m_cfgWords.insert( addr, value ); }

    protected:
        QString m_name;
        eMcu*   m_mcu;

        QHash<uint16_t, uint16_t> m_cfgWords; // Config words
};

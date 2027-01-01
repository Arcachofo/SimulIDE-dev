/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuconfigword.h"

class Pic18Ccp;
#include "e-element.h"

class McuPin;

class PicConfigWord : public ConfigWord
{
    public:
        PicConfigWord( eMcu* mcu, QString name );
        ~PicConfigWord();

 static ConfigWord* createCfgWord( eMcu* mcu, QString name, QString type );

    protected:
        void configClk( uint8_t fosc );
        void configWdt( bool wdte );
        void configRst( bool mclr );
};

class PicConfigWord00 : public PicConfigWord
{
    public:
        PicConfigWord00( eMcu* mcu, QString name );
        ~PicConfigWord00();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

class PicConfigWord01 : public PicConfigWord
{
    public:
        PicConfigWord01( eMcu* mcu, QString name );
        ~PicConfigWord01();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

class PicConfigWord02 : public PicConfigWord
{
    public:
        PicConfigWord02( eMcu* mcu, QString name );
        ~PicConfigWord02();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

class PicConfigWord03 : public PicConfigWord
{
    public:
        PicConfigWord03( eMcu* mcu, QString name );
        ~PicConfigWord03();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

class PicConfigWord04 : public PicConfigWord
{
    public:
        PicConfigWord04( eMcu* mcu, QString name );
        ~PicConfigWord04();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

class PicConfigWord05 : public PicConfigWord
{
    public:
        PicConfigWord05( eMcu* mcu, QString name );
        ~PicConfigWord05();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;
};

// PIC18F4520: config bytes at 0x300000.. (word addrs 0x180000..., truncated
// to uint16_t by the host ConfigWord API: 0x0000, 0x0001, ...)
class PicConfigWord06 : public PicConfigWord
{
    public:
        PicConfigWord06( eMcu* mcu, QString name );
        ~PicConfigWord06();

        virtual bool setCfgWord( uint16_t addr, uint16_t data ) override;

        void setCcp2( Pic18Ccp* ccp2 ) { m_ccp2 = ccp2; }

    private:
        Pic18Ccp* m_ccp2;
};

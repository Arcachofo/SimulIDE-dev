/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QWidget>

class QAbstractSlider;
class QVBoxLayout;
class CustomDial;
class CustomSlider;

class DialWidget : public QWidget
{
    Q_OBJECT
    
    public:
        DialWidget( QWidget* parent=nullptr );
        ~DialWidget();

        double scale() { return m_scale; }
        void setScale( double s );

        void setSize( int size );

        void setType( int type );

        void setValue( int v );
        int value();

        void setSingleStep( int s );
        void setMaximum( int m );

        QAbstractSlider* dial() { return m_dial; }

    protected:
        virtual void paintEvent( QPaintEvent* e ) override;

        int m_size;
        double m_scale;

        QVBoxLayout* m_verticalLayout;

        QAbstractSlider* m_dial;
        CustomDial*      m_knob;
        CustomSlider*    m_slider;
};

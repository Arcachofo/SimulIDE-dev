/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "custombutton.h"
#include "mainwindow.h"

#include <QPainter>
#include <QColor>

CustomButton::CustomButton( QWidget* parent )
            : QToolButton( parent )
{
    m_round = false;

    QFont f = this->font();
    f.setFamily( MainWindow::self()->defaultFontName() );
    f.setPixelSize(11);
    setFont( f );

    setCursor( Qt::PointingHandCursor );
    setAttribute( Qt::WA_TranslucentBackground );
}

void CustomButton::paintEvent( QPaintEvent* )
{
    QPainter painter(this);
    painter.setRenderHint( QPainter::Antialiasing ); // Smooth out the circle
    QPen pen = painter.pen();

    if( m_round )                       // SMD tact switch cap: round black button
    {
        bool down = this->isDown() || isChecked();
        double w = width();
        double h = height();
        double d = qMin( w, h )-1;
        double off = down ? 0.7 : 0.25;
        QRectF rect( (w-d)/2+off, (h-d)/2+off, d-off*2, d-off*2 );

        QRadialGradient grad( rect.center()-QPointF( d/5, d/5 ), d*0.7 );
        if( down ){
            grad.setColorAt( 0, QColor( 45, 45, 45 ) );
            grad.setColorAt( 1, QColor( 10, 10, 10 ) );
        }else{
            grad.setColorAt( 0, QColor( 80, 80, 80 ) );
            grad.setColorAt( 1, QColor( 25, 25, 25 ) );
        }
        painter.setPen( QPen( QColor( 0, 0, 0 ), 0.8 ) );
        painter.setBrush( grad );
        painter.drawEllipse( rect );

        pen.setColor( QColor( 200, 200, 200 ) );
        painter.setPen( pen );
        painter.drawText( rect, Qt::AlignCenter, text() );
        return;
    }

    int h = height()-2;
    int w = width();

    pen.setColor( QColor( 110, 110, 110 ) );
    painter.setPen( pen );
    painter.drawRoundedRect( QRectF( .8, .8, w-2+.4, h+.4 ),2,2 );
    painter.setPen( QPen(Qt::NoPen) );

    QRectF rect;
    QLinearGradient linearGrad( QPointF(w/2, 0), QPointF(w/2, h) );

    if( this->isDown() || isChecked() ){
        linearGrad.setColorAt( 0, QColor( 230, 230, 230 ) );
        linearGrad.setColorAt( 1, QColor( 180, 180, 180 ) );
        rect = QRectF( 1.3, 1.3, w-2, h );
    }else{
        linearGrad.setColorAt(0, Qt::white);
        linearGrad.setColorAt(1, QColor( 200, 200, 200 ) );
        rect = QRectF( 1, 1, w-2, h );
    }
    painter.setBrush( linearGrad );
    painter.drawRoundedRect( rect, 2, 2 );

    pen.setColor( QColor( 0, 0, 20 ) );
    painter.setPen( pen );
    painter.drawText( rect, Qt::AlignCenter, text() );
}

/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <algorithm>
#include <QApplication>
#include <QToolTip>

#include "thememanager.h"
#include "mainwindow.h"
#include "componentlist.h"
#include "circuitwidget.h"
#include "editorwindow.h"
#include "circuit.h"

ThemeManager* ThemeManager::m_pSelf = nullptr;

ThemeManager::ThemeManager()
{
    m_pSelf = this;

    m_darkColors.resize( 4 );
    m_lightColors.resize( 4 );
    m_colors.resize( 4 );

    m_darkColors[0] = 0xFF1E1E28;  // Circuit back, Comp back
    m_darkColors[1] = 0xFF30303A;  // Circuit fore
    m_darkColors[2] = 0xFF000000;  // Comp back
    m_darkColors[3] = 0xFFD0D0C5;  // Comp fore, Pin, Conn

    m_lightColors[0] = 0xFFF0F0D2;
    m_lightColors[1] = 0xFFD2D2D2;
    m_lightColors[2] = 0xFFFFFFFF;
    m_lightColors[3] = 0xFF000000;

    for( uint i=0; i<m_colors.size(); ++i )
        m_colors[i] = m_lightColors[i];


    QPalette palette( QColor( 0xff2d2d2d ) );
    //qDebug() << palette.window().color().name();

    //palette.setColor( QPalette::Light          , QColor( 0xff404040 ) );
    //palette.setColor( QPalette::Midlight       , QColor( 0xff3c3c3c ) );
    //palette.setColor( QPalette::Mid            , QColor( 0xff1b1b1b ) );
    //palette.setColor( QPalette::Dark           , QColor( 0xff121212 ) );

    palette.setColor( QPalette::Active  , QPalette::WindowText  , QColor( 0xfff0f0f0 ) );
    palette.setColor( QPalette::Inactive, QPalette::WindowText  , QColor( 0xffd0d0d0 ) );
    palette.setColor( QPalette::Disabled, QPalette::WindowText  , QColor( 0xff707070 ) );
    palette.setColor( QPalette::Active  , QPalette::Text        , QColor( 0xfff0f0e0 ) );
    palette.setColor( QPalette::Inactive, QPalette::Text        , QColor( 0xffd0d0c0 ) );
    palette.setColor( QPalette::Disabled, QPalette::Text        , QColor( 0xff606060 ) );
    //palette.setColor( QPalette::Active, QPalette::BrightText  , QColor( 0xffff0000 ) );
    palette.setColor( QPalette::Active  , QPalette::ButtonText  , QColor( 0xfff0f0e0 ) );
    palette.setColor( QPalette::Inactive, QPalette::ButtonText  , QColor( 0xffe0e0d0 ) );
    palette.setColor( QPalette::Disabled, QPalette::ButtonText  , QColor( 0xff808080 ) );


    palette.setColor( QPalette::Inactive, QPalette::Base        , QColor( 0xff25252E ) );
    palette.setColor( QPalette::Active  , QPalette::Base        , QColor( 0xff1E1E28 ) );
    palette.setColor( QPalette::Active  , QPalette::Window      , QColor( 0xff282828 ) );
    palette.setColor( QPalette::Active  , QPalette::Button      , QColor( 0xff323232 ) );

    //palette.setColor( QPalette::Shadow         , QColor( 0xff000000 ) );
    //palette.setColor( QPalette::AlternateBase  , QColor( 0xff141414 ) );
    palette.setColor( QPalette::ToolTipBase    , QColor( 0xff3c3c46 ) );
    palette.setColor( QPalette::ToolTipText    , QColor( 0xffe8e8e0 ) );
    palette.setColor( QPalette::PlaceholderText, QColor( 0xff808080 ) );
    palette.setColor( QPalette::Link           , QColor( 0xff64aaff ) );
    palette.setColor( QPalette::LinkVisited    , QColor( 0xffb48cff ) );

    //palette.setColor( QPalette::Active, QPalette::Highlight, QColor( 0xff2828ff ) );
    //palette.setColor( QPalette::Disabled, QPalette::Window, QColor( 0xff282828 ) ); // Disabled icons

    m_darkPalette = palette;

    m_lightToolTip = QToolTip::palette();    // Tooltips have their own palette
    m_darkToolTip  = m_lightToolTip;
    m_darkToolTip.setColor( QPalette::ToolTipBase, palette.color( QPalette::ToolTipBase ) );
    m_darkToolTip.setColor( QPalette::ToolTipText, palette.color( QPalette::ToolTipText ) );
}
ThemeManager::~ThemeManager(){}

void ThemeManager::setTheme( Theme theme )
{
    if( m_currentTheme == theme ) return;;
    m_currentTheme = theme;
    m_isDark = m_currentTheme == Theme::Dark;

    QApplication::setPalette( m_isDark ? m_darkPalette : m_lightPalette );
    QToolTip::setPalette( m_isDark ? m_darkToolTip : m_lightToolTip );

    ComponentList::self()->setTheme( m_isDark );
    CircuitWidget::self()->updateIcons();
    EditorWindow::self()->updateIcons();
    MainWindow::self()->updateIcons();

    for( uint i=0; i<m_colors.size(); ++i )
        m_colors[i] = m_isDark? m_darkColors[i] : m_lightColors[i];

    for( auto it = m_themeCallbacks.begin(); it != m_themeCallbacks.end(); )
    {
        if( it->first.isNull() ) { it = m_themeCallbacks.erase( it ); continue; } // Owner deleted
        it->second();
        ++it;
    }
    Circuit::self()->update();
}

void ThemeManager::setTextColor( QWidget* w, QColor light, QColor dark )
{
    QColor c = color( light, dark );
    QPalette p = w->palette();
    for( QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive } )
    {
        p.setColor( g, QPalette::WindowText, c );
        p.setColor( g, QPalette::Text      , c );
    }
    w->setPalette( p );
}

QString ThemeManager::backStyle( QColor back )
{
    int luma = ( 299*back.red() + 587*back.green() + 114*back.blue() )/1000; // Perceived brightness
    QColor text = luma > 140 ? QColor( Qt::black ) : QColor( Qt::white );
    return "background-color:"+back.name()+"; color:"+text.name()+";";
}

void ThemeManager::onThemeChange( QObject* owner, std::function<void()> f )
{
    // Remove callbacks of deleted owners
    auto isDead = []( const ThemeCallback& cb ){ return cb.first.isNull(); };
    m_themeCallbacks.erase( std::remove_if( m_themeCallbacks.begin(), m_themeCallbacks.end(), isDead ),
                            m_themeCallbacks.end() );

    m_themeCallbacks.push_back( { QPointer<QObject>( owner ), f } );
    f();
}

uint32_t* ThemeManager::getColorPtr( uint index )
{
    if( index >= m_colors.size() ) index = 0;
    return &m_colors[index];
}

QIcon ThemeManager::icon( QString iconFile )
{
    if( m_isDark ) return invertPixmap( QPixmap(iconFile) );
    else           return QIcon( iconFile );
}

QPixmap ThemeManager::invertPixmap( QPixmap pixmap )
{
    QImage image = pixmap.toImage();
    image = image.convertToFormat( QImage::Format_ARGB32 );

    bool ok = true;
    for( int y=0; y<image.height(); ++y ) {
        for( int x=0; x<image.width(); ++x ) {
            QRgb pixel = image.pixel( x, y );
            if( qAlpha( pixel ) == 0) continue;
            if( !qIsGray( pixel ) ) { ok = false; break; }

            int gray = 255-qBlue( pixel );
            if( gray > 235 ) gray = 235;
            image.setPixel( x, y, qRgba(gray, gray, gray*.9, qAlpha(pixel)) );
        }
    }
    if( ok ) return QPixmap::fromImage( image ) ;
    else     return pixmap;
}

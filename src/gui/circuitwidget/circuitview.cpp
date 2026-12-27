/***************************************************************************
 *   Copyright (C) 2010 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include <QSvgGenerator>
#include <QMimeData>
#include <QFileDialog>
#include <QMessageBox>
#include <QImageWriter>
#include <QSettings>
#include <QGuiApplication>
#include <QScrollBar>
#include <QTreeWidgetItem>

#include "circuitview.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "componentlist.h"
#include "thememanager.h"
#include "mainwindow.h"
#include "component.h"
#include "subcircuit.h"
#include "utils.h"
#include "e-diode.h"
#include "linker.h"

#define tr(str) QCoreApplication::translate("CircuitView",str)

CircuitView*  CircuitView::m_pSelf = nullptr;

CircuitView::CircuitView( QWidget *parent )
           : QGraphicsView( parent )
{
    setObjectName( "CircuitView" );
    m_pSelf = this;

    //setBackgroundBrush(QColor("red"));

    m_scale = 1;
    m_help = "";
    m_circuit   = nullptr;
    m_enterItem = nullptr;
    m_waitForDragStart = false;

    //viewport()->setFixedSize( 3200, 2400 );
    bool scrollBars = MainWindow::self()->settings()->value( "Circuit/showScroll" ).toBool();
    setShowScroll( scrollBars );

    //setViewportUpdateMode( QGraphicsView::FullViewportUpdate );
    //setCacheMode( CacheBackground );
    //setRenderHint( QPainter::Antialiasing );
    setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    setTransformationAnchor( AnchorUnderMouse );
    setResizeAnchor( AnchorUnderMouse );
    setDragMode( RubberBandDrag );

    setAcceptDrops(true);
}
CircuitView::~CircuitView() { }

void CircuitView::clear()
{
    if( m_circuit ){
        m_circuit->clearCircuit();
        m_circuit->deleteLater();
    }
    m_circuit = new Circuit( 3200, 2400, this );
    setScene( m_circuit );
    resetTransform();
    m_scale = 1;
    m_enterItem = nullptr;
    centerOn( 0, 0 );
}

void CircuitView::setShowScroll( bool show )
{
    m_showScroll = show;
    if( show ){
        setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOn );
        setVerticalScrollBarPolicy( Qt::ScrollBarAlwaysOn );
        MainWindow::self()->settings()->setValue( "Circuit/showScroll", "true" );
    }else{
        setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
        setVerticalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
        MainWindow::self()->settings()->setValue( "Circuit/showScroll", "false" );
}   }

void CircuitView::wheelEvent( QWheelEvent* event )
{
    QPoint delta = event->angleDelta();
    qreal scaleFactor = pow( 2.0, delta.y()/700.0 );
    scale( scaleFactor, scaleFactor );
    m_scale *= scaleFactor;
}

void CircuitView::dragEnterEvent( QDragEnterEvent* event )
{
    m_enterItem = nullptr;

    QString text  = event->mimeData()->text();

    if( text.startsWith( "file://" ) )
    {
        QGraphicsView::dragEnterEvent( event );
        return;
    }

    QStringList data = text.split(",");
    if( data.size() != 2 ) return;

    QString type = data.last();
    QString name = data.first();

    if( type.isEmpty() || name.isEmpty() ) return;

    event->accept(); // Not moving items in the list (this will prevent removing items from the list)

    m_enterItem = m_circuit->createComponent( type, name, mapToScene( event->pos() ).toPoint() );
    if( m_enterItem )
    {
        m_circuit->clearSelection();
        m_enterItem->setSelected( true );
        this->setFocus();
    }
}

void CircuitView::dragMoveEvent( QDragMoveEvent* event )
{
    event->accept();
    if( !m_enterItem ) return;

    QPointF itemPos = mapToScene( event->pos() );
    if( !m_enterItem->freeMove( false ) ) itemPos = toGrid( itemPos );
    m_enterItem->moveTo( itemPos );
}

void CircuitView::dragLeaveEvent( QDragLeaveEvent* event )
{
    event->accept();
    if( !m_enterItem ) return;

    m_circuit->removeComp( m_enterItem );
    Circuit::self()->removeLastUndo();
    m_enterItem = nullptr;
}

void CircuitView::mousePressEvent( QMouseEvent* event )
{
    m_waitForDragStart = false;

    if( event->button()   == Qt::LeftButton )
    {
        if( event->modifiers() & Qt::ControlModifier
         && event->modifiers() & Qt::ShiftModifier
         && !m_circuit->is_constarted() )                   // Prepare Copy by drag
        {
            QGraphicsItem* item = itemAt( event->pos() );
            if( item ){                                                 // Check if item exists before start drag:
                while ( item->parentItem() ) item = item->parentItem(); // Make sure the item deselected is the top graphic item.

                if( !item->isSelected() ) m_circuit->clearSelection();  // If the comp is not selected when drag starts, clear all the selections.
                else                      item->setSelected( false );
                m_mousePressPos = event->pos();
                m_waitForDragStart = true;
            }
        }
        else if( event->modifiers() & Qt::ShiftModifier
            && !(event->modifiers() & Qt::ControlModifier) )
        {
            event->accept();
            setDragMode( QGraphicsView::ScrollHandDrag );
        }
    }
    else if( event->button() == Qt::MiddleButton )
    {
        event->accept();
        setDragMode( QGraphicsView::ScrollHandDrag );

        QGraphicsView::mousePressEvent( event );
        if( event->isAccepted() ) return;

        event = new QMouseEvent( QEvent::MouseButtonPress, event->pos(),
                                 Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier );
    }
    QGraphicsView::mousePressEvent( event );
}

void CircuitView::mouseMoveEvent( QMouseEvent* event )
{
    if( m_waitForDragStart )
    {
        m_waitForDragStart = false;

        if( event->modifiers() & Qt::ControlModifier
         && event->modifiers() & Qt::ShiftModifier
         && !m_circuit->selectedItems().isEmpty() )     // Start Copy by drag
        {
            event->accept();
            m_circuit->beginCircuitBatch();     // Do this to force paste() to not save changes
            m_circuit->copy( m_mousePressPos ); // Component move after paste() will save changes
            m_circuit->paste( event->pos() );   // paste() will call beginUndoStep()
        }
    }
    QGraphicsView::mouseMoveEvent( event );
}

void CircuitView::mouseReleaseEvent( QMouseEvent* event )
{
    if( event->button() == Qt::MiddleButton
     || ( event->button() == Qt::LeftButton
        && event->modifiers() & Qt::ShiftModifier
        && !(event->modifiers() & Qt::ControlModifier) ) )
    {
        event->accept();
        QMouseEvent eve( QEvent::MouseButtonRelease, event->pos(),
            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier   );

        QGraphicsView::mouseReleaseEvent( &eve );
    }
    else QGraphicsView::mouseReleaseEvent( event );

    if( dragMode() != QGraphicsView::RubberBandDrag )
        setDragMode( QGraphicsView::RubberBandDrag );
}

void CircuitView::overrideCursor( const QCursor &cursor )
{
    setDragMode( QGraphicsView::ScrollHandDrag );
    setCursor( cursor );
    setDragMode( QGraphicsView::RubberBandDrag );
}

void CircuitView::contextMenuEvent( QContextMenuEvent* event )
{
    if( CircuitWidget::self()->isHiddenGui() ) return;

    if( Linker::m_selecComp ){ // Cancel link to components
        Linker::stopLinking();
        return;
    }
    QGuiApplication::restoreOverrideCursor();
    QGraphicsView::contextMenuEvent( event );

    if( m_circuit->is_constarted() ) m_circuit->deleteNewConnector();
    else if( !event->isAccepted() )
    {
        QPointF eventPos = mapToScene( event->globalPos() ) ;
        m_eventpoint = mapToScene( event->pos()  );

        QMenu menu;

        menu.addSeparator();

        QAction* pasteAction = menu.addAction( ThemeManager::self()->icon(":/paste.svg"),tr("Paste")+"\tCtrl+V");
        connect( pasteAction, &QAction::triggered,
                        this, &CircuitView::slotPaste, Qt::UniqueConnection );

        QAction* undoAction = menu.addAction( ThemeManager::self()->icon(":/undo.svg"),tr("Undo")+"\tCtrl+Z");
        connect( undoAction, &QAction::triggered,
                  m_circuit, &Circuit::undo, Qt::UniqueConnection );

        QAction* redoAction = menu.addAction( ThemeManager::self()->icon(":/redo.svg"),tr("Redo")+"\tCtrl+Y");
        connect( redoAction, &QAction::triggered,
                  m_circuit, &Circuit::redo, Qt::UniqueConnection );

        menu.addSeparator();

        QAction* importCircAct = menu.addAction( ThemeManager::self()->icon(":/open.svg"), tr("Import Circuit") );
        connect(importCircAct, &QAction::triggered,
                         this, &CircuitView::importCirc, Qt::UniqueConnection );

        QAction* saveImgAct = menu.addAction( ThemeManager::self()->icon(":/saveimage.svg"), tr("Save Circuit as Image") );
        connect( saveImgAct, &QAction::triggered,
                       this, &CircuitView::saveImage, Qt::UniqueConnection );

        /*QAction* createBomAct = menu.addAction( ThemeManager::self()->icon(":/savecirc.png"), tr("Bill of Materials") );
        connect(createBomAct, &QAction::triggered,
                   m_circuit, &Circuit::bom, Qt::UniqueConnection );*/

        menu.exec( mapFromScene( eventPos ) );
}   }

QRectF CircuitView::selectedRect()
{
    QRectF rect;
    for( QGraphicsItem* item : m_circuit->items() )
        if( item->isSelected() ) rect |= item->sceneBoundingRect();
    return rect;
}

void CircuitView::zoomToFit()
{
    QRectF rect = m_circuit->itemsBoundingRect();
    fitInView( rect, Qt::KeepAspectRatio );
}

void CircuitView::zoomSelected()
{
    fitInView( selectedRect(), Qt::KeepAspectRatio );
}

void CircuitView::zoomOne()
{
    resetTransform();
    m_scale = 1;
}

void CircuitView::importCirc() { Circuit::self()->importCircuit(); }

void CircuitView::slotPaste() { m_circuit->paste( m_eventpoint ); }

void CircuitView::saveImage()
{
    QString circPath = changeExt( Circuit::self()->getFilePath(), ".png" );
    
    QString filter;
    QString fileName = QFileDialog::getSaveFileName( MainWindow::self()
                            , tr( "Save as Image" )
                            , circPath
                            , "PNG (*.png);;JPEG (*.jpeg);;BMP (*.bmp);;SVG (*.svg);;All (*.*)", &filter );
    if( !fileName.isEmpty() )
    {
        QString ext = QFileInfo( fileName ).suffix().toLower();
        if( ext != "svg" && !QImageWriter::supportedImageFormats().contains( ext.toLatin1() ) ) // No valid extension: add it
        {
            if     ( filter.startsWith("JPEG") ) ext = "jpeg";
            else if( filter.startsWith("BMP")  ) ext = "bmp";
            else if( filter.startsWith("SVG")  ) ext = "svg";
            else                                 ext = "png";
            fileName += "."+ext;

            if( QFileInfo::exists( fileName ) // Dialog didn't check this name
             && QMessageBox::question( MainWindow::self(), tr("Save as Image")
                    , QCoreApplication::translate("QFileDialog","%1 already exists.\nDo you want to replace it?").arg( QFileInfo( fileName ).fileName() )
                    , QMessageBox::Yes | QMessageBox::No, QMessageBox::No ) != QMessageBox::Yes ) return;
        }
        QString error;
        if( ext == "svg" )
        {
            QSvgGenerator svgGen;

            svgGen.setFileName( fileName );
            svgGen.setSize( QSize(3200, 2400) );
            svgGen.setViewBox( QRect(0, 0, 3200, 2400) );
            svgGen.setTitle("Circuit Name");
            svgGen.setDescription("Generated by SimulIDE");

            QFile file( fileName );
            if( file.open( QFile::WriteOnly ) )
            {
                file.close();
                QPainter painter( &svgGen );
                m_circuit->render( &painter );
            }
            else error = file.errorString();
        }else{
            QImageWriter writer( fileName );
            if( !writer.write( this->grab().toImage() ) ) error = writer.errorString();
        }
        if( !error.isEmpty() )
            QMessageBox::warning( MainWindow::self(), tr("Save as Image")
                , QCoreApplication::translate("Circuit","Cannot write file %1:\n%2.").arg( fileName ).arg( error ) );
}   }

void CircuitView::drawBackground( QPainter* p, const QRectF &rect )
{
    p->fillRect( rect, QColor( 175, 175, 180 ) );
    m_circuit->drawBackground( p, rect );
}

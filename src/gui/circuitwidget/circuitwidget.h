/***************************************************************************
 *   Copyright (C) 2010 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QMenu>
#include <QToolBar>
#include <QVBoxLayout>

#include "circuitview.h"
#include "outpaneltext.h"

class QSplitter;
class QLabel;
class AboutDialog;
class AppDialog;
class InfoWidget;
class CurrentWidget;
class QToolButton;

class MAINMODULE_EXPORT CircuitWidget : public QWidget
{
    Q_OBJECT

    public:
        CircuitWidget( QWidget *parent );
        ~CircuitWidget();

 static CircuitWidget* self() { return m_pSelf; }

        void clear();
        void hideGui();
        bool isHiddenGui() { return m_hideGui; }

        int  recentCount() { return m_recentCount; }
        void setRecentCount( int n );

        void setError( QString error );
        void setMsg(QString msg , int type);

        void powerCircOn();
        void powerCircOff();
        void powerCircDebug();
        void pauseDebug();
        void debugPaused();
        void resumeDebug();
        void updtAppDialog();

        void updateIcons();

        void simDebugMessage( QString msg ) { m_outPane.appendLine( msg.remove("\"") ); }

        QSplitter* splitter() { return m_mainSplitter; }
        QSplitter* panelSplitter() { return m_panelSplitter; }
        
    public slots:
        bool newCircuit();
        void openRecentFile();
        void openCirc();
        void loadCirc( QString path );
        void saveCirc( QString file );
        void saveCirc();
        void saveCircAs();
        void powerCirc();
        void pauseCirc();
        void settApp();
        void openInfo();
        void about();

    signals:
        void dataAvailable( int uart, const QByteArray &data );
        
    private:
        void createActions();
        void createToolBars();

 static CircuitWidget* m_pSelf;

        enum { MaxRecentFiles = 50 };
        void updateRecentFiles();
        void updateRecentFileActions();

        bool m_paused;
        bool m_hideGui;

        int m_recentCount;

        QVBoxLayout  m_verticalLayout;
        CircuitView  m_circView;
        OutPanelText m_outPane;
        
        QToolBar m_circToolBar;

        QLabel* m_msgLabel;
        CurrentWidget* m_currentWidget;
        InfoWidget* m_infoWidget;

        QSplitter* m_mainSplitter;
        QSplitter* m_panelSplitter;

        QAction* recentFileActs[MaxRecentFiles];
        QAction* newCircAct;
        QAction* openCircAct;
        QAction* saveCircAct;
        QAction* saveCircAsAct;
        QAction* zoomFitAct;
        QAction* zoomSelAct;
        QAction* zoomOneAct;
        QAction* powerCircAct;
        QAction* pauseSimAct;
        QAction* settAppAct;
        QAction* infoAct;
        QAction* aboutAct;
        QAction* aboutQtAct;

        QToolButton* m_fileButton;
        QToolButton* m_infoButton;
        
        QMenu m_fileMenu;
        QMenu m_infoMenu;
        
        QString m_curCirc;
        QString m_lastCircDir;

        AppDialog*   m_appPropW;
        AboutDialog* m_about;
};

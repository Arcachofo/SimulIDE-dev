/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QWidget>
#include <QMenu>
#include <QHash>

#include "compbase.h"
#include "codeeditor.h"
#include "outpaneltext.h"

class QTabWidget;
class QToolBar;
class CodeEditor;
class DocPage;
class FindReplace;
class QToolButton;
class QFileSystemWatcher;

class EditorWidget : public QWidget, public CompBase
{
    Q_OBJECT

    public:
        EditorWidget( QWidget* parent );
        ~EditorWidget();

        int  fontSize() { return m_fontSize; }
        void setFontSize( int size );

        int  tabSize() { return m_tabSize; }
        void setTabSize( int size );

        int  recentCount() { return m_recentCount; }
        void setRecentCount( int n );

        bool showSpaces() { return m_showSpaces; }
        void setShowSpaces( bool show );

        bool spaceTabs() { return m_spaceTabs; }
        void setSpaceTabs( bool on );

        bool closeParenthesis() { return m_autoClose & 1<<0; }
        void setCloseParenthesis( bool c );

        bool closeBraces() { return m_autoClose & 1<<1; }
        void setCloseBraces( bool c );

        bool closeBrackets() { return m_autoClose & 1<<2; }
        void setCloseBrackets( bool c );

        bool closeQuotes() { return m_autoClose & 1<<3; }
        void setCloseQuotes( bool c );

        bool closeSquotes() { return m_autoClose & 1<<4; }
        void setCloseSquotes( bool c );

        bool close();

       CodeEditor* getCodeEditor();

       QString tabString() { return m_tab; }

       QFont getFont() { return m_font; }
       void scaleFont( int s ) { setFontSize( qBound( 3, m_fontSize+s, 60 ) ); }

       QStringList getFiles() { return m_fileList.keys(); }
       void restoreFile( QString filePath );

       void closePage( QWidget* page );

       void updateIcons();

    public slots:
       void loadFile( QString filePath );
       bool save();
       virtual void pause(){;}
       virtual void stop(){;}
       virtual void run(){;}
       void findReplaceDialog();
       void reload();
       void updateDoc( int tab=0 );

    protected slots:
        void confEditor();
        void confFile();
        void confCompiler();
        void openRecentFile();
        void newFile();
        void open();
        bool saveAs();
        void closeTab(int);
        void documentWasModified();

        void fileChangedOnDisk( const QString& path );

        void cut()   { getCodeEditor()->cut(); }
        void copy()  { getCodeEditor()->copy(); }
        void paste() { getCodeEditor()->paste(); }
        void undo()  { getCodeEditor()->undo(); }
        void redo()  { getCodeEditor()->redo(); }

        virtual void debug(){;}
        virtual void step(){;}
        virtual void stepOver(){;}
        virtual void reset() {;}
        void compile() { getCodeEditor()->compile(); } /// m_compiler.compile( getCodeEditor()->getFilePath() );

        virtual bool upload() {return false;}

    protected:
        void docShowSpaces( CodeEditor* ce );

        void setAutoClose( int ac ) { m_autoClose = ac; }

        QList<CodeEditor*> getCodeEditors();

        void dropEvent( QDropEvent* event );
        void dragEnterEvent( QDragEnterEvent* event);
        void keyPressEvent( QKeyEvent* event );

        void createWidgets();
        void createActions();
        void createToolBars();

        void readSettings();
        void writeSettings();

        void enableFileActs( bool enable );
        void enableDebugActs( bool enable );
        void setStepActs( bool s );

        enum { MaxRecentFiles = 50 };
        int m_recentCount;
        void addRecentFile( QString filePath );
        void updateRecentFileActions();

        bool maybeSave();
        bool saveFile( QString fileName );

        void addDocument( QString file, bool main );
        int calcTabstopWidth();

        void syncWatchedFiles();

        QFont m_font;
        int m_fontSize;
        int m_tabSize;

        QString m_tab;

        bool m_showSpaces;
        bool m_spaceTabs;
        uint8_t m_autoClose;

        OutPanelText m_outPane;

        QString     m_lastDir;
        QHash<QString, QWidget*> m_fileList;

        QTabWidget*  m_docWidget;
        FindReplace* m_findRepDialog;

        QFileSystemWatcher* m_fileWatcher;
        bool m_savingFile;

        QMenu m_settingsMenu;
        QMenu m_fileMenu;

        QToolBar* m_editorToolBar;
        QToolBar* m_findToolBar;
        QToolBar* m_compileToolBar;
        QToolBar* m_debuggerToolBar;

        QToolButton* m_settingsButton;
        QToolButton* m_fileButton;

        QAction* confEditAct;
        QAction* confFileAct;
        QAction* confCompAct;

        QAction* recentFileActs[MaxRecentFiles];
        QAction* newAct;
        QAction* openAct;
        QAction* saveAct;
        QAction* saveAsAct;
        QAction* aboutAct;
        QAction* aboutQtAct;
        QAction* undoAct;
        QAction* redoAct;

        QAction* cutAct;
        QAction* copyAct;
        QAction* pasteAct;

        QAction* debugAct;

        QAction* stepAct;
        QAction* stepOverAct;
        QAction* runAct;
        QAction* pauseAct;
        QAction* resetAct;
        QAction* stopAct;
        QAction* compileAct;
        QAction* loadAct;
        QAction* findQtAct;
};

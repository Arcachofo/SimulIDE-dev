/***************************************************************************
 *   Copyright (C) 2024 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QCoreApplication>
#include <QTimer>
#include <QDebug>

#include "batchtest.h"
#include "component.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "simulator.h"

bool BatchTest::m_running = false;
QString BatchTest::m_currentFile;
QStringList BatchTest::m_failedTests;
QStringList BatchTest::m_circFiles;
QList<Component*> BatchTest::m_testUnits;

void BatchTest::doBatchTest( QString folder )
{
    QDir dir = QDir(folder);
    if( !dir.exists() )
    {
        qDebug() <<"Folder doesn't exist:" << Qt::endl << folder;
        QCoreApplication::exit( 1 );
        return;
    }
    m_failedTests.clear();
    m_circFiles.clear();

    prepareTest( dir );

    if( m_circFiles.isEmpty() )
    {
        qDebug() << "No Circuits to test in:" << Qt::endl << folder;
        QCoreApplication::exit( 1 );
        return;
    }
    m_running = true;
    runNextCircuit();
}

void BatchTest::prepareTest( QDir baseDir )
{
    QStringList circList = baseDir.entryList( {"*.sim2","*.sim1"}, QDir::Files );

    for( QString file : circList )
        m_circFiles.append( baseDir.absoluteFilePath( file ) );

    QStringList dirList = baseDir.entryList( {"*"}, QDir::Dirs );
    for( QString dir : dirList )
    {
        if( dir == "." || dir == "..") continue;
        if( !baseDir.cd( dir ) ) continue;

        prepareTest( baseDir );
        baseDir.cd("..");
    }
}

void BatchTest::runNextCircuit()
{
    CircuitWidget::self()->powerCircOff();

    if( m_circFiles.isEmpty() )  // All tests completed
    {
        m_running = false;

        if( m_failedTests.isEmpty() ) qDebug() << "All tests passed";
        else {
            qDebug() << m_failedTests.size() << "Tests failed:";
            for( QString file : m_failedTests ) qDebug() << file;
        }
        Circuit::self()->clearCircuit(); // Components must be deleted before closing
        QCoreApplication::exit( m_failedTests.isEmpty() ? 0 : 1 ); // Exit code for scripts
        return;
    }
    m_currentFile = m_circFiles.takeFirst();

    m_running = true; // Before loading: no message boxes
    qDebug() << "Testing" << m_currentFile;
    CircuitWidget::self()->loadCirc( m_currentFile );

    m_testUnits.clear();
    CircuitWidget::self()->powerCircOn();   // Test units in this Circuit are added here

    if( m_testUnits.isEmpty() )
    {
        qDebug() << "No tests in this Circuit";
        m_running = false;
    }
    QTimer::singleShot( 100, BatchTest::checkFinished );
}

void BatchTest::checkFinished()
{
    if( m_running && !Simulator::self()->isRunning() ) // Simulation stopped by an error: tests will never finish
    {
        if( !m_failedTests.contains( m_currentFile ) ) m_failedTests.append( m_currentFile );
        m_running = false;
    }
    if( m_running ) QTimer::singleShot( 100, BatchTest::checkFinished );
    else            BatchTest::runNextCircuit();
}

void BatchTest::addTestUnit( Component* c )
{
    if( !m_testUnits.contains( c ) ) m_testUnits.append( c );
}

void BatchTest::testCompleted( Component* c, bool ok ) // A test unit completed (could be more in this Circuit)
{
    m_testUnits.removeAll( c );

    if( !ok ){  // Test failed
        if( !m_failedTests.contains( m_currentFile) ) m_failedTests.append( m_currentFile );
    }
    if( m_testUnits.isEmpty() ) m_running = false; // All test units in this Circuit finished
}


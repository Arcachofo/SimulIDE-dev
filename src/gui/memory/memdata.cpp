/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QTranslator>
#include <QFileDialog>
#include <QMessageBox>
#include <QDialog>
#include <QVBoxLayout>

#include "mainwindow.h"
#include "memdata.h"
#include "memtable.h"
#include "simulator.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "mcuconfigword.h"
#include "e_mcu.h"
#include "utils.h"

eMcu* MemData::m_eMcu = nullptr;

MemData::MemData()
{
    m_memTable  = nullptr;
    m_memDialog = nullptr;
}
MemData::~MemData()
{
    if( !m_memDialog ) return;

    // The table lives inside the dialog, so the dialog takes it along.
    m_memDialog->deleteLater();
}

void MemData::showTable( int dataSize, int wordBytes )
{
    if( !m_memTable )
    {
        // MemTable stays a plain widget (it is also a tab in the MCU monitor),
        // so it is hosted in a QDialog here. A parented QDialog is centered over
        // the circuit window on first show, which a plain window is not.
        m_memDialog = new QDialog( CircuitWidget::self() );
        m_memDialog->setWindowFlags( Qt::Window | Qt::WindowTitleHint | Qt::Tool
                                   | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint );

        QVBoxLayout* layout = new QVBoxLayout( m_memDialog );
        layout->setContentsMargins( 0, 0, 0, 0 );

        m_memTable = new MemTable( m_memDialog, dataSize, wordBytes );
        layout->addWidget( m_memTable );
    }
    // Fit the window to the table's current columns and rows before showing,
    // so a table whose word size or length changed is not cut off.
    m_memDialog->adjustSize();
    m_memDialog->show();
}

bool MemData::loadData( QVector<int>* toData, bool resize, int bits )
{
    bool running = Simulator::self()->simState() > SIM_PAUSED;
    if( running ) Simulator::self()->pauseSim();

    QString dir = changeExt( Circuit::self()->getFilePath(), ".data" );
    QString fileName = QFileDialog::getOpenFileName( nullptr, "MemData::loadData", dir,
                       simulideTr( "MemData", "All files (*.*);;.data (*.data);;.bin (*.bin)"));

    bool ok = false;
    if( !fileName.isEmpty() )
        ok = loadFile( toData, fileName, resize, bits );

    if( running ) Simulator::self()->resumeSim();

    return ok;
}

bool MemData::loadFile( QVector<int>* toData, QString file, bool resize, int bits, eMcu* eMcu )
{
    m_eMcu = eMcu;
    if( eMcu ) return loadHex( toData, file, resize, bits ); // MCUs file must be hex format

    if( resize ) toData->resize( 1 );

    QString ext = getFileExt( file ).toLower();

    bool ok = false;
    if     ( ext == ".data" ) ok = loadDat( toData, file, resize );
    else if( ext == ".hex"
          || ext == ".ihx" )  ok = loadHex( toData, file, resize, bits ); // Intel Hex Format
    else                      ok = loadBin( toData, file, resize, bits ); // Binary Format

    m_eMcu = nullptr;
    return ok;
}

bool MemData::loadDat( QVector<int>* toData, QString file, bool resize )
{
    QStringList lines = fileToStringList( file, "MemData::loadTxt" );

    int addr = 0;
    int dataEnd = toData->size()-1;

    for( QString line : lines )
    {
        line = line.replace("\t", "").replace(" ", "");
        if( line.isEmpty() ) continue;

        QStringList words = line.split( "," );
        words.removeAll(QString(""));

        while( !words.isEmpty() )
        {
            QString sdata = words.takeFirst();
            bool ok = false;
            int data = sdata.toInt( &ok, 10 );
            if( !ok ) continue;

            if( resize ){
                dataEnd++;
                toData->resize( dataEnd+1 );
            }
            if( addr > dataEnd ) break;
            toData->replace( addr, data );
            addr++;
        }
        if( !words.isEmpty() && ( addr > dataEnd ) )
        {
            qDebug() << "\nMemData::loadDat: Data doesn't fit in Memory"<<dataEnd<<"\n";
            return false;
    }   }
    return true;
}

bool MemData::loadHex( QVector<int>* toData, QString file, bool resize, int bits )
{
    qDebug() <<"Loading hex file:\n"<<file<<"\n";
    QStringList lineList = fileToStringList( file, "MemData::loadHex" );

    int nLine = 0;
    int addr;
    int addrBase = 0;
    int nBytes;
    int type;
    int checksum;
    int dataEnd = toData->size()-1;
    int WordSize = bits/8;
    if( WordSize < 1 ) WordSize = 1;

    bool ok;

    // Addresses in hex files are byte addresses: a line can start or end in the middle of a word.
    int wordAddr = -1; // Word being joined, -1: none
    uint32_t word = 0;
    uint32_t mask = 0; // Bits of this word present in the file

    auto writeWord = [&]() -> bool
    {
        if( wordAddr < 0 ) return true;
        int wAddr = wordAddr;
        wordAddr = -1;

        if( resize ){
            dataEnd++;
            toData->resize( dataEnd+1 );
        }
        if( wAddr <= dataEnd )
        {
            toData->replace( wAddr, (toData->at( wAddr ) & ~mask) | word ); // Keep bytes not in the file
            return true;
        }
        uint16_t cfgWord = word | ~mask; // Bytes not in the file: erased
        if( m_eMcu && m_eMcu->setCfgWord( wAddr, cfgWord ) ) return true;

        qDebug() << "    Warning: PGM End reached at Line"<<QString::number( nLine )
                 <<"\n    Address:"<<"0x"+QString::number( wAddr, 16 )<<"> PMG End:"<<"0x"+QString::number( dataEnd, 16 ).toUpper()
                 <<"\n    TODO: Config word ??"<<"\n";
        return false;
    };

    for( QString line : lineList )
    {
        checksum = 0;
        line = line.remove( " " );
        if( line.isEmpty() ) continue;

        if( !(line.left(1) == ":") ){
            qDebug() << "    Error: Wrong Start code at line "+QString::number(nLine);
            return false;
        }
        line = line.remove( 0, 1 );

        nBytes = line.left( 2 ).toInt( &ok, 16 );
        int lineSize = 2+4+2+nBytes*2+2;
        if( line.size() != lineSize ){
            qDebug() << "    Error: Wrong line size at line "+QString::number(nLine);
            return false;
        }
        checksum += nBytes;

        addr = addrBase+line.mid( 2, 4 ).toInt( &ok, 16 );
        checksum += line.mid( 2, 2 ).toInt( &ok, 16 );
        checksum += line.mid( 4, 2 ).toInt( &ok, 16 );

        type = line.mid( 6, 2 ).toInt( &ok, 16 );
        if     ( type == 1 ) { writeWord(); return true; } // Reached End Of File
        else if( type == 2 );             // Extended Segment Address
        else if( type == 4 );             // Extended Linear Address
        else if( type != 0 )
        {
            qDebug() <<"    Warning: Not supported Record type:"<<type<<"at line"<<QString::number(nLine);
            continue;
        }
        checksum += type;
        int i;
        for( i=8; i<8+nBytes*2; i+=2 )
        {
            uint32_t byte = line.mid( i, 2 ).toInt( &ok, 16 );
            checksum += byte;
            if( type != 0 ) continue;

            if( addr/WordSize != wordAddr )
            {
                if( !writeWord() ) return true;
                wordAddr = addr/WordSize;
                word = mask = 0;
            }
            int shift = 8*(addr%WordSize); // Little-endian
            word = (word & ~(0xFFu<<shift)) | byte<<shift;
            mask |= 0xFFu<<shift;
            addr++;
        }
        if( type == 2 )
        {
            addrBase = (line.mid( 8, 4 ).toInt( &ok, 16 ))*16;
            qDebug() <<"    Extended Segment Address:"<< "0x"+QString::number( addrBase, 16 ).toUpper();
        }
        else if( type == 4 )
        {
            addrBase = (line.mid( 8, 4 ).toInt( &ok, 16 ))<<16;
            qDebug() <<"    Extended Linear Address:"<< "0x"+QString::number( addrBase, 16 ).toUpper();
        }
        checksum += line.mid( i, 2 ).toInt( &ok, 16 );
        if( checksum & 0xFF ){
            qDebug() << "    Error: CheckSum Error at line "+QString::number(nLine+1);
            return false;
        }
        nLine++;
    }
    qDebug() << "    Error: No End Of File reached";
    return false;
}

bool MemData::loadBin(QVector<int>* toData, QString file, bool resize, int bits )
{
    int bytes = (bits+7)/8;
    int dataEnd = toData->size()-1;

    QByteArray ba = fileToByteArray( file, "MemData::loadData" );
    int memSize = ba.size()/bytes;

    if( resize )
    {
        dataEnd = memSize-1;
        toData->resize( memSize );
    }
    for( int i=0; i<memSize; i++ )
    {
        if( i > dataEnd ){
            qDebug() << "\nMemData::loadBin: Data doesn't fit in Memory"<<dataEnd<<"\n";
            return false;
        }
        int data = 0;
        for( int by=0; by<bytes; by++ )  // Join bytes little-endian
        {
            uint8_t val = ba.at( i*bytes+by );
            data |= val << 8*by;
        }
        toData->replace( i, data );
    }
    return true;
}

void MemData::saveData( QVector<int>* data, int bits )
{
    bool running = Simulator::self()->simState() > SIM_PAUSED;
    if( running ) Simulator::self()->pauseSim();

    QString dir = changeExt( Circuit::self()->getFilePath(), ".data" );

    QString fileName = QFileDialog::getSaveFileName( MainWindow::self(),
                       simulideTr( "MemData", "Save Data" ), dir,
                       simulideTr( "MemData", "All files (*.*);;.data (*.data);;.bin (*.bin)"));

    if( !fileName.isEmpty() )
    {
        QFile outFile( fileName );
        int bytes = (bits+7)/8;
        int i = 0;

        if( fileName.endsWith(".data") )
        {
            QString output = "";
            for( int val : *data )
            {
                QString sval = QString::number( val );
                while( sval.length() < 4) sval.prepend( " " );
                output += sval;

                if( i == 15 ) { output += "\n"; i = 0; }
                else          { output += ",";  i++;  }
            }
            if( !outFile.open( QFile::WriteOnly | QFile::Text ) )
            {
                 QMessageBox::warning(nullptr, "MemData::saveData",
                 simulideTr( "MemData", "Cannot write file %1:\n%2.").arg(fileName).arg(outFile.errorString()));
            }else{
                QTextStream toFile( &outFile );
                toFile << output;
                outFile.close();
        }   }
        else                          // Binary Format
        {
            if( !outFile.open( QFile::WriteOnly ) )
            {
                  QMessageBox::warning(nullptr, "MemData::saveData",
                  simulideTr( "MemData", "Cannot write file %1:\n%2.").arg(fileName).arg(outFile.errorString()));
            }else{
                for( int val : *data ){
                    for( int by=0; by<bytes; by++ ) // Separate bytes little-endian
                    {
                        char byte = val & 0xFF;
                        val >>= 8;
                        outFile.write( &byte, 1 );
                }   }
                outFile.close();
        }   }
    }
    if( running ) Simulator::self()->resumeSim();
}

void MemData::saveDat( QVector<int>* data, int bits )
{

}

void MemData::saveHex( QVector<int>* data, int bits ) /// TODO
{

}

void MemData::saveBin( QVector<int>* data, int bits )
{

}

QString MemData::getMem( QVector<int>* data )
{
    QString m;
    int size = data->size();
    if( size > 0 )
    {
        bool empty = true;
        for( int i=size-1; i>=0; --i )
        {
            int val = data->at( i );
            if( val != 0 ) empty = false;
            if( empty ) continue;
            m.prepend( QString::number( val )+"," );
    }   }
    return m;
}

void MemData::setMem( QVector<int>* data, QString m )
{
    if( m.isEmpty() ) return;

    QStringList list = m.split(",");
    int i = 0;
    for( QString val : list )
    {
        if( i >= data->size() ) break;
        data->replace( i, val.toInt() );
        i++;
}   }

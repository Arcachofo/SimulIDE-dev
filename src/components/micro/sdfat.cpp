/***************************************************************************
 *   Copyright (C) 2026 by ElectronicWings                                 *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

/*   Modified 2026 by Santiago González                                    *
 *   santigoro@gmail.com                                                   *
 *                                                                         */

#include <QIODevice>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QSet>
#include <QDebug>

#include <string.h>

#include "sdfat.h"

namespace {

const quint32 SEC_SIZE = 512;

inline quint16 rd16( const uchar* p ){ return (quint16)(p[0] | (p[1]<<8)); }
inline quint32 rd32( const uchar* p ){ return (quint32)p[0] | ((quint32)p[1]<<8)
                                            | ((quint32)p[2]<<16) | ((quint32)p[3]<<24); }
inline void wr16( uchar* p, quint16 v ){ p[0]= v & 0xFF; p[1]= (v>>8) & 0xFF; }
inline void wr32( uchar* p, quint32 v ){ p[0]= v & 0xFF; p[1]= (v>>8) & 0xFF;
                                         p[2]= (v>>16) & 0xFF; p[3]= (v>>24) & 0xFF; }

bool writeZeros( QFile& f, quint32 sectors )
{
    if( !sectors ) return true;
    const quint32 chunkSecs = 64;
    const QByteArray chunk( chunkSecs*SEC_SIZE, '\0' );
    while( sectors )
    {
        const quint32 n = qMin( sectors, chunkSecs );
        if( f.write( chunk.constData(), (qint64)n*SEC_SIZE ) < 0 ) return false;
        sectors -= n;
    }
    return true;
}

// ---------------------------------------------------------------- reading ---

struct Volume{
    QIODevice* dev      = nullptr;
    quint32 volStart    = 0;   // first sector of the volume (absolute)
    quint32 bps         = SEC_SIZE;
    quint32 spc         = 1;
    quint32 rsvd        = 1;
    quint32 numFats     = 2;
    quint32 rootEnts    = 0;
    quint32 fatSecs     = 0;
    quint32 totSecs     = 0;
    quint32 fatStart    = 0;   // absolute sector of the first FAT
    quint32 rootStart   = 0;   // absolute sector of the root dir (FAT12/16)
    quint32 rootDirSecs = 0;
    quint32 dataStart   = 0;   // absolute sector holding cluster 2
    quint32 clusters    = 0;
    quint32 rootClus    = 0;   // FAT32 only
    int     fatType     = 0;   // 12, 16 or 32
};

// Short reads (past the end of a truncated image) come back as zeros rather
// than failing: a corrupt tail should lose data, not abort the whole walk.
bool readSectors( QIODevice* dev, quint64 sector, quint32 count, quint32 bps, QByteArray& out )
{
    const qint64 want = (qint64)count * bps;
    if( !dev->seek( (qint64)sector * bps ) ) return false;
    out = dev->read( want );
    if( out.size() < 0 ) return false;
    if( out.size() < want ) out.append( QByteArray( want - out.size(), '\0' ) );
    return true;
}

bool parseVolume( QIODevice* dev, Volume& v )
{
    QByteArray sec0;
    if( !readSectors( dev, 0, 1, SEC_SIZE, sec0 ) ) return false;
    const uchar* p = (const uchar*)sec0.constData();
    if( p[510] != 0x55 || p[511] != 0xAA ) return false;

    // Sector 0 is either the volume boot record (superfloppy) or an MBR. Real
    // cards use an MBR, but plenty of images floating around are superfloppy.
    quint32 volStart = 0;
    const quint16 bps0 = rd16( p+0x0B );
    const bool looksLikeBpb = ( p[0] == 0xEB || p[0] == 0xE9 )
                           && ( bps0 == 512 || bps0 == 1024 || bps0 == 2048 || bps0 == 4096 )
                           && p[0x0D] != 0;
    if( !looksLikeBpb )
    {
        for( int i=0; i<4; ++i )                    // first usable partition wins
        {
            const uchar* e = p + 0x1BE + 16*i;
            const quint32 start = rd32( e+8 );
            const quint32 count = rd32( e+12 );
            if( e[4] == 0 || !start || !count ) continue;
            volStart = start;
            break;
        }
        if( !volStart ) return false;
    }

    QByteArray bsData = sec0;
    if( volStart && !readSectors( dev, volStart, 1, SEC_SIZE, bsData ) ) return false;

    const uchar* b = (const uchar*)bsData.constData();
    if( b[510] != 0x55 || b[511] != 0xAA ) return false;

    v.dev      = dev;
    v.volStart = volStart;
    v.bps      = rd16( b+0x0B );
    v.spc      = b[0x0D];
    v.rsvd     = rd16( b+0x0E );
    v.numFats  = b[0x10];
    v.rootEnts = rd16( b+0x11 );
    v.fatSecs  = rd16( b+0x16 );
    if( !v.fatSecs ) v.fatSecs = rd32( b+0x24 );   // BPB_FATSz32

    if( v.bps != 512 && v.bps != 1024 && v.bps != 2048 && v.bps != 4096 ) return false;
    if( !v.spc || (v.spc & (v.spc-1)) ) return false;   // must be a power of two
    if( !v.rsvd || !v.numFats || !v.fatSecs ) return false;

    const quint32 tot16 = rd16( b+0x13 );
    v.totSecs = tot16 ? tot16 : rd32( b+0x20 );
    if( !v.totSecs ) return false;

    v.rootDirSecs = (v.rootEnts*32 + v.bps-1)/v.bps;
    v.fatStart    = v.volStart + v.rsvd;
    v.rootStart   = v.fatStart + v.numFats*v.fatSecs;
    v.dataStart   = v.rootStart + v.rootDirSecs;

    const quint32 sysSecs = v.rsvd + v.numFats*v.fatSecs + v.rootDirSecs;
    if( sysSecs >= v.totSecs ) return false;
    v.clusters = (v.totSecs - sysSecs)/v.spc;
    if( !v.clusters ) return false;

    v.fatType = v.clusters < 4085 ? 12 : (v.clusters < 65525 ? 16 : 32);
    if( v.fatType == 32 ) v.rootClus = rd32( b+0x2C );

    return true;
}

quint32 nextCluster( const Volume& v, quint32 clus )
{
    QByteArray sec;
    if( v.fatType == 32 )
    {
        const quint64 off = (quint64)clus*4;
        if( !readSectors( v.dev, v.fatStart + off/v.bps, 1, v.bps, sec ) ) return 0;
        return rd32( (const uchar*)sec.constData() + off % v.bps ) & 0x0FFFFFFF;
    }
    if( v.fatType == 16 )
    {
        const quint64 off = (quint64)clus*2;
        if( !readSectors( v.dev, v.fatStart + off/v.bps, 1, v.bps, sec ) ) return 0;
        return rd16( (const uchar*)sec.constData() + off % v.bps );
    }
    // FAT12 entries are 12 bits, so one can straddle a sector boundary: read
    // two sectors and index into the pair.
    const quint64 off = (quint64)clus + clus/2;
    if( !readSectors( v.dev, v.fatStart + off/v.bps, 2, v.bps, sec ) ) return 0;
    const quint16 val = rd16( (const uchar*)sec.constData() + off % v.bps );
    return (clus & 1) ? (val >> 4) : (val & 0x0FFF);
}

bool isEoc( const Volume& v, quint32 c )
{
    if( v.fatType == 12 ) return c >= 0x0FF8;
    if( v.fatType == 16 ) return c >= 0xFFF8;
    return c >= 0x0FFFFFF8;
}

// maxBytes < 0 reads the whole chain (directories, whose size field is 0).
QByteArray readChain( const Volume& v, quint32 firstClus, qint64 maxBytes )
{
    QByteArray out;
    quint32 clus  = firstClus;
    quint32 guard = 0;

    while( clus >= 2 && clus < v.clusters+2 && !isEoc( v, clus ) )
    {
        QByteArray data;
        const quint64 sector = (quint64)v.dataStart + (quint64)(clus-2)*v.spc;
        if( !readSectors( v.dev, sector, v.spc, v.bps, data ) ) break;
        out.append( data );

        if( maxBytes >= 0 && out.size() >= maxBytes ) break;
        if( ++guard > v.clusters ) break;      // corrupt chain looping on itself
        clus = nextCluster( v, clus );
    }
    if( maxBytes >= 0 && out.size() > maxBytes ) out.truncate( maxBytes );
    return out;
}

QByteArray rootDirData( const Volume& v )
{
    if( v.fatType == 32 ) return readChain( v, v.rootClus, -1 );

    QByteArray out;
    readSectors( v.dev, v.rootStart, v.rootDirSecs, v.bps, out );
    return out;
}

QString shortName( const uchar* e )
{
    QString base, ext;
    for( int i=0; i< 8; ++i ) if( e[i] > 0x20 ) base += QChar( (ushort)e[i] );
    for( int i=8; i<11; ++i ) if( e[i] > 0x20 ) ext  += QChar( (ushort)e[i] );

    if( base.isEmpty() ) return QString();
    if( e[0] == 0x05 ) base[0] = QChar( (ushort)0xE5 );  // 0xE5 escaped as 0x05
    if( e[12] & 0x08 ) base = base.toLower();            // NT case flags
    if( e[12] & 0x10 ) ext  = ext.toLower();

    return ext.isEmpty() ? base : base+"."+ext;
}

QString lfnChunk( const uchar* e )   // 13 UTF-16 chars split over 3 runs
{
    static const int off[13] = { 1,3,5,7,9, 14,16,18,20,22,24, 28,30 };
    QString s;
    for( int i=0; i<13; ++i )
    {
        const quint16 c = rd16( e+off[i] );
        if( c == 0x0000 || c == 0xFFFF ) break;
        s += QChar( c );
    }
    return s;
}

void walkDir( const Volume& v, const QByteArray& dir, const QString& prefix, int depth,
              QVector<SdFat::Entry>& out, qint64& budget, QSet<quint32>& seenDirs )
{
    if( depth > 16 ) return;

    QString lfn;
    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar* e = (const uchar*)dir.constData() + off;

        if( e[0] == 0x00 ) break;                            // end of directory
        if( e[0] == 0xE5 ){ lfn.clear(); continue; }         // deleted

        const quint8 attr = e[11];
        if( (attr & 0x0F) == 0x0F ){                         // long name fragment:
            lfn.prepend( lfnChunk( e ) );                    // stored last part first
            continue;
        }
        if( attr & 0x08 ){ lfn.clear(); continue; }          // volume label

        QString name = lfn.isEmpty() ? shortName( e ) : lfn;
        lfn.clear();
        if( name.isEmpty() || name == "." || name == ".." ) continue;
        name.replace( '/', '_' );                            // keep names inside their folder
        name.remove( '\\' );

        quint32 clus = rd16( e+26 );
        if( v.fatType == 32 ) clus |= (quint32)rd16( e+20 ) << 16;
        const quint32 size = rd32( e+28 );

        if( attr & 0x10 )                                    // directory
        {
            if( clus < 2 || seenDirs.contains( clus ) ) continue;
            seenDirs.insert( clus );
            walkDir( v, readChain( v, clus, -1 ), prefix+name+"/", depth+1, out, budget, seenDirs );
        }
        else
        {
            if( budget <= 0 ) return;
            QByteArray data = (clus >= 2) ? readChain( v, clus, size ) : QByteArray();
            budget -= data.size();
            out.append( { prefix+name, data } );
        }
    }
}

// ----------------------------------------------------------------- writing ---

bool writeSectors( QIODevice* dev, quint64 sector, quint32 bps, const QByteArray& data )
{
    if( !dev->seek( (qint64)sector * bps ) ) return false;
    return dev->write( data ) == data.size();
}

// Cached FAT lookup: scanning for free clusters touches every entry, and one
// sector read per cluster would mean tens of thousands of reads per upload.
class FatScan
{
    public:
        FatScan( const Volume& v ) : m_v( v ) {}

        quint32 entry( quint32 clus )
        {
            if( m_v.fatType == 12 ) return nextCluster( m_v, clus );   // tiny volumes

            const quint32 width = (m_v.fatType == 32) ? 4 : 2;
            const quint64 off   = (quint64)clus*width;
            const quint64 sec   = m_v.fatStart + off/m_v.bps;

            if( sec != m_sec ){
                if( !readSectors( m_v.dev, sec, 1, m_v.bps, m_buf ) ) return 1; // in use: skip
                m_sec = sec;
            }
            const uchar* p = (const uchar*)m_buf.constData() + off % m_v.bps;
            return (width == 4) ? (rd32( p ) & 0x0FFFFFFF) : rd16( p );
        }

    private:
        const Volume& m_v;
        quint64    m_sec = ~0ULL;
        QByteArray m_buf;
};

bool setFatEntry( const Volume& v, quint32 clus, quint32 val )
{
    for( quint32 i=0; i<v.numFats; ++i )
    {
        const quint64 fatStart = v.fatStart + (quint64)i*v.fatSecs;
        QByteArray sec;

        if( v.fatType == 32 )
        {
            const quint64 off = (quint64)clus*4;
            if( !readSectors( v.dev, fatStart + off/v.bps, 1, v.bps, sec ) ) return false;
            uchar* p = (uchar*)sec.data() + off % v.bps;
            wr32( p, (rd32( p ) & 0xF0000000) | (val & 0x0FFFFFFF) );   // top 4 bits reserved
            if( !writeSectors( v.dev, fatStart + off/v.bps, v.bps, sec ) ) return false;
        }
        else if( v.fatType == 16 )
        {
            const quint64 off = (quint64)clus*2;
            if( !readSectors( v.dev, fatStart + off/v.bps, 1, v.bps, sec ) ) return false;
            wr16( (uchar*)sec.data() + off % v.bps, (quint16)val );
            if( !writeSectors( v.dev, fatStart + off/v.bps, v.bps, sec ) ) return false;
        }
        else
        {   // FAT12: 12 bit entries share bytes with their neighbours
            const quint64 off = (quint64)clus + clus/2;
            if( !readSectors( v.dev, fatStart + off/v.bps, 2, v.bps, sec ) ) return false;
            uchar* p = (uchar*)sec.data() + off % v.bps;
            const quint16 cur = rd16( p );
            wr16( p, (clus & 1) ? (quint16)((cur & 0x000F) | (val << 4))
                                : (quint16)((cur & 0xF000) | (val & 0x0FFF)) );
            if( !writeSectors( v.dev, fatStart + off/v.bps, v.bps, sec ) ) return false;
        }
    }
    return true;
}

QVector<quint32> findFreeClusters( const Volume& v, quint32 count )
{
    QVector<quint32> out;
    if( !count ) return out;

    FatScan scan( v );
    for( quint32 c=2; c < v.clusters+2; ++c )
    {
        if( scan.entry( c ) != 0 ) continue;
        out.append( c );
        if( (quint32)out.size() == count ) return out;
    }
    return QVector<quint32>();   // not enough free space
}

bool writeChain( const Volume& v, const QVector<quint32>& chain, const QByteArray& data )
{
    const quint32 clusBytes = v.spc*v.bps;
    for( int i=0; i<chain.size(); ++i )
    {
        QByteArray piece = data.mid( (qint64)i*clusBytes, clusBytes );
        if( piece.size() < (int)clusBytes ) piece.append( QByteArray( clusBytes - piece.size(), '\0' ) );
        if( !writeSectors( v.dev, (quint64)v.dataStart + (quint64)(chain[i]-2)*v.spc, v.bps, piece ) )
            return false;
    }
    return true;
}

bool linkChain( const Volume& v, const QVector<quint32>& chain )
{
    const quint32 eoc = (v.fatType == 12) ? 0x0FFF : (v.fatType == 16 ? 0xFFFF : 0x0FFFFFFF);
    for( int i=0; i<chain.size(); ++i )
        if( !setFatEntry( v, chain[i], (i+1 < chain.size()) ? chain[i+1] : eoc ) ) return false;
    return true;
}

void freeChain( const Volume& v, quint32 firstClus )
{
    quint32 clus  = firstClus;
    quint32 guard = 0;
    while( clus >= 2 && clus < v.clusters+2 && !isEoc( v, clus ) )
    {
        const quint32 next = nextCluster( v, clus );
        setFatEntry( v, clus, 0 );
        if( ++guard > v.clusters ) break;
        clus = next;
    }
}

QVector<quint32> chainOf( const Volume& v, quint32 firstClus )
{
    QVector<quint32> out;
    quint32 clus = firstClus;
    while( clus >= 2 && clus < v.clusters+2 && !isEoc( v, clus ) )
    {
        out.append( clus );
        if( (quint32)out.size() > v.clusters ) break;
        clus = nextCluster( v, clus );
    }
    return out;
}

// FAT32 keeps a cached free-cluster count; leave it as "unknown" rather than
// stale, or fsck reports a free cluster summary mismatch after our writes.
void invalidateFsInfo( const Volume& v )
{
    if( v.fatType != 32 ) return;

    QByteArray bs;
    if( !readSectors( v.dev, v.volStart, 1, v.bps, bs ) ) return;
    const quint16 fsInfoSec = rd16( (const uchar*)bs.constData() + 0x30 );
    if( !fsInfoSec || fsInfoSec == 0xFFFF ) return;

    QByteArray fsi;
    if( !readSectors( v.dev, v.volStart + fsInfoSec, 1, v.bps, fsi ) ) return;
    uchar* p = (uchar*)fsi.data();
    if( rd32( p ) != 0x41615252 ) return;      // not an FSInfo sector
    wr32( p+488, 0xFFFFFFFF );                 // free count: unknown
    wr32( p+492, 0xFFFFFFFF );                 // next free hint: unknown
    writeSectors( v.dev, v.volStart + fsInfoSec, v.bps, fsi );
}

// A directory is either the FAT12/16 root — a fixed region that cannot grow —
// or a cluster chain, which can. Everything below works on both so the explorer
// can operate anywhere on the card, not just in the root.
struct DirLoc{
    bool    fixedRoot = false;
    quint32 firstClus = 0;
};

DirLoc rootLoc( const Volume& v )
{
    DirLoc loc;
    if( v.fatType == 32 ) loc.firstClus = v.rootClus;
    else                  loc.fixedRoot = true;
    return loc;
}

QByteArray readDir( const Volume& v, const DirLoc& loc )
{
    if( !loc.fixedRoot ) return readChain( v, loc.firstClus, -1 );

    QByteArray out;
    readSectors( v.dev, v.rootStart, v.rootDirSecs, v.bps, out );
    return out;
}

bool writeDir( const Volume& v, const DirLoc& loc, const QByteArray& data )
{
    if( loc.fixedRoot )
        return writeSectors( v.dev, v.rootStart, v.bps, data.left( v.rootDirSecs*v.bps ) );

    return writeChain( v, chainOf( v, loc.firstClus ), data );
}

// Append one zeroed cluster to a directory. The FAT12/16 root is a fixed size
// region, so it can only ever hold its rootEntCnt entries.
bool growDir( const Volume& v, const DirLoc& loc, QByteArray& data )
{
    if( loc.fixedRoot ) return false;

    const QVector<quint32> more = findFreeClusters( v, 1 );
    if( more.isEmpty() ) return false;

    const QVector<quint32> chain = chainOf( v, loc.firstClus );
    const quint32 eoc = (v.fatType == 12) ? 0x0FFF : (v.fatType == 16 ? 0xFFFF : 0x0FFFFFFF);
    if( chain.isEmpty()
     || !setFatEntry( v, chain.last(), more.first() )
     || !setFatEntry( v, more.first(), eoc )
     || !writeChain( v, more, QByteArray() ) )   // zero the new cluster
        return false;

    data.append( QByteArray( v.spc*v.bps, '\0' ) );
    return true;
}

quint8 sfnChecksum( const QByteArray& name11 )
{
    quint8 sum = 0;
    for( int i=0; i<11; ++i )
        sum = (quint8)(((sum & 1) << 7) + (sum >> 1) + (quint8)name11[i]);
    return sum;
}

bool isSfnChar( QChar c )
{
    static const QString extra = "$%'-_@~`!(){}^#&";
    return c.isDigit() || (c.unicode() < 128 && c.isLetter()) || extra.contains( c );
}

QByteArray makeName11( QString base, QString ext )
{
    QByteArray n11( 11, ' ' );
    for( int i=0; i<base.size() && i<8; ++i )  n11[i]   = (char)base[i].toLatin1();
    for( int i=0; i<ext.size()  && i<3; ++i )  n11[8+i] = (char)ext[i].toLatin1();
    return n11;
}

// Split a user name into an 8.3 alias. needsLfn tells the caller whether the
// original survives the trip (plain uppercase 8.3 needs no long-name entries).
void toShortName( const QString& name, QString& base, QString& ext, bool& needsLfn )
{
    const int dot = name.lastIndexOf('.');
    QString b = (dot > 0) ? name.left( dot )   : name;
    QString e = (dot > 0) ? name.mid( dot+1 )  : QString();

    QString cb, ce;
    needsLfn = false;
    for( QChar c : b ){
        if( isSfnChar( c ) ) cb += c.toUpper();
        else               { needsLfn = true; if( c != ' ' && c != '.' ) cb += '_'; }
    }
    for( QChar c : e ){
        if( isSfnChar( c ) ) ce += c.toUpper();
        else               { needsLfn = true; if( c != ' ' && c != '.' ) ce += '_'; }
    }
    if( cb.isEmpty() ) cb = "FILE";
    if( cb.size() > 8 || ce.size() > 3 ) needsLfn = true;
    if( b != cb || e != ce )             needsLfn = true;   // case or charset changed

    base = cb.left( 8 );
    ext  = ce.left( 3 );
}

// Every 8.3 name currently used in a directory, so aliases stay unique.
QSet<QByteArray> usedNames( const QByteArray& dir )
{
    QSet<QByteArray> used;
    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar* e = (const uchar*)dir.constData() + off;
        if( e[0] == 0x00 ) break;
        if( e[0] == 0xE5 ) continue;
        if( (e[11] & 0x0F) == 0x0F ) continue;
        used.insert( QByteArray( (const char*)e, 11 ) );
    }
    return used;
}

QByteArray uniqueName11( const QByteArray& dir, QString base, QString ext, bool needsLfn )
{
    const QSet<QByteArray> used = usedNames( dir );

    QByteArray n11 = makeName11( base, ext );
    if( !needsLfn && !used.contains( n11 ) ) return n11;

    for( int i=1; i<1000; ++i )                 // BASE~1.EXT, BASE~2.EXT, ...
    {
        const QString tail = "~"+QString::number( i );
        n11 = makeName11( base.left( qMax( 1, 8-tail.size() ) )+tail, ext );
        if( !used.contains( n11 ) ) return n11;
    }
    return n11;
}

QByteArray makeDirEntry( const QByteArray& name11, quint8 attr, quint32 clus, quint32 size )
{
    QByteArray e( 32, '\0' );
    uchar* p = (uchar*)e.data();
    memcpy( p, name11.constData(), 11 );
    p[11] = attr;

    const QDateTime now = QDateTime::currentDateTime();
    const QDate d = now.date();
    const QTime t = now.time();
    const quint16 dosDate = (quint16)(((d.year()-1980) << 9) | (d.month() << 5) | d.day());
    const quint16 dosTime = (quint16)((t.hour() << 11) | (t.minute() << 5) | (t.second()/2));

    wr16( p+0x0E, dosTime );   // creation
    wr16( p+0x10, dosDate );
    wr16( p+0x12, dosDate );   // last access
    wr16( p+0x14, (quint16)(clus >> 16) );
    wr16( p+0x16, dosTime );   // last write
    wr16( p+0x18, dosDate );
    wr16( p+0x1A, (quint16)(clus & 0xFFFF) );
    wr32( p+0x1C, size );

    return e;
}

QByteArray makeLfnEntries( const QString& longName, const QByteArray& name11 )
{
    const quint8 chk = sfnChecksum( name11 );

    QVector<quint16> chars;
    for( QChar c : longName ) chars.append( c.unicode() );
    chars.append( 0x0000 );
    while( chars.size() % 13 ) chars.append( 0xFFFF );

    const int chunks = chars.size()/13;
    static const int off[13] = { 1,3,5,7,9, 14,16,18,20,22,24, 28,30 };

    QByteArray out;
    for( int idx=chunks; idx >= 1; --idx )      // last chunk is stored first
    {
        QByteArray e( 32, '\0' );
        uchar* p = (uchar*)e.data();
        p[0]  = (uchar)(idx | (idx == chunks ? 0x40 : 0));
        p[11] = 0x0F;
        p[13] = chk;
        for( int i=0; i<13; ++i ) wr16( p+off[i], chars[(idx-1)*13 + i] );
        out.append( e );
    }
    return out;
}

// One located directory entry. setOff is where its long-name entries start, so
// the whole set can be deleted or replaced together.
struct FoundEntry{
    int     setOff = -1;   // first entry of the set (LFN entries, or the 8.3 one)
    int     sfnOff = -1;   // the 8.3 entry itself
    quint32 clus   = 0;
    quint32 size   = 0;
    quint8  attr   = 0;
    QString name;
};

bool findEntry( const Volume& v, const QByteArray& dir, const QString& name, FoundEntry& out )
{
    QString lfn;
    int setOff = -1;

    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar* e = (const uchar*)dir.constData() + off;
        if( e[0] == 0x00 ) break;
        if( e[0] == 0xE5 ){ lfn.clear(); setOff = -1; continue; }

        const quint8 attr = e[11];
        if( (attr & 0x0F) == 0x0F ){
            if( setOff < 0 ) setOff = off;
            lfn.prepend( lfnChunk( e ) );
            continue;
        }
        if( attr & 0x08 ){ lfn.clear(); setOff = -1; continue; }   // volume label

        const QString entryName = lfn.isEmpty() ? shortName( e ) : lfn;
        if( entryName.compare( name, Qt::CaseInsensitive ) == 0 )
        {
            out.setOff = (setOff >= 0) ? setOff : off;
            out.sfnOff = off;
            out.attr   = attr;
            out.size   = rd32( e+28 );
            out.clus   = rd16( e+26 );
            if( v.fatType == 32 ) out.clus |= (quint32)rd16( e+20 ) << 16;
            out.name   = entryName;
            return true;
        }
        lfn.clear();
        setOff = -1;
    }
    return false;
}

// Mark an entry set as deleted. The caller decides whether its clusters are
// released too — a rename keeps them, a replace frees them.
void markDeleted( QByteArray& dir, const FoundEntry& found )
{
    for( int off=found.setOff; off <= found.sfnOff; off += 32 )
        *((uchar*)dir.data() + off) = 0xE5;
}

// Every live entry of a directory (folders and files, no "." or ".."), with
// its long-name set resolved the same way findEntry does.
QVector<FoundEntry> allEntries( const Volume& v, const QByteArray& dir )
{
    QVector<FoundEntry> out;
    QString lfn;
    int setOff = -1;

    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar* e = (const uchar*)dir.constData() + off;
        if( e[0] == 0x00 ) break;
        if( e[0] == 0xE5 ){ lfn.clear(); setOff = -1; continue; }

        const quint8 attr = e[11];
        if( (attr & 0x0F) == 0x0F ){
            if( setOff < 0 ) setOff = off;
            lfn.prepend( lfnChunk( e ) );
            continue;
        }
        if( attr & 0x08 ){ lfn.clear(); setOff = -1; continue; }   // volume label

        const QString name = lfn.isEmpty() ? shortName( e ) : lfn;
        if( !name.isEmpty() && name != "." && name != ".." )
        {
            FoundEntry f;
            f.setOff = (setOff >= 0) ? setOff : off;
            f.sfnOff = off;
            f.attr   = attr;
            f.size   = rd32( e+28 );
            f.clus   = rd16( e+26 );
            if( v.fatType == 32 ) f.clus |= (quint32)rd16( e+20 ) << 16;
            f.name   = name;
            out.append( f );
        }
        lfn.clear();
        setOff = -1;
    }
    return out;
}

// Delete everything inside the directory starting at firstClus, recursively,
// and free its clusters. The directory itself is kept (the caller removes it).
bool deleteChildren( const Volume& v, quint32 firstClus, int depth )
{
    if( depth > 16 ) return false;

    DirLoc loc;
    loc.fixedRoot = false;
    loc.firstClus = firstClus;
    QByteArray dir = readDir( v, loc );

    for( const FoundEntry& child : allEntries( v, dir ) )
    {
        if( (child.attr & 0x10) && child.clus >= 2 )
            if( !deleteChildren( v, child.clus, depth+1 ) ) return false;

        if( child.clus >= 2 ) freeChain( v, child.clus );
        markDeleted( dir, child );
    }
    return writeDir( v, loc, dir );
}

// Offset of `count` consecutive free slots, or -1.
int findFreeSlots( const QByteArray& dir, int count )
{
    int run = 0;
    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar first = (uchar)dir.at( off );
        if( first == 0x00 || first == 0xE5 ){
            if( ++run == count ) return off - 32*(count-1);
        }
        else run = 0;
    }
    return -1;
}

// Offset of the end-of-directory marker (the first 0x00 entry), or the end of
// the data. Entries must be written from here on when the directory grows: a
// 0x00 slot terminates the directory for every conforming reader, so anything
// placed after a gap — Arduino's SdFat included — is simply never seen.
int endOfDirOffset( const QByteArray& dir )
{
    for( int off=0; off+32 <= dir.size(); off += 32 )
        if( (uchar)dir.at( off ) == 0x00 ) return off;
    return dir.size();
}

// Resolve a '/' separated path to the directory it names; "" is the root.
bool findDirPath( const Volume& v, const QString& path, DirLoc& loc )
{
    loc = rootLoc( v );
    for( const QString& part : path.split( '/', Qt::SkipEmptyParts ) )
    {
        FoundEntry found;
        if( !findEntry( v, readDir( v, loc ), part, found ) ) return false;
        if( !(found.attr & 0x10) || found.clus < 2 ) return false;   // not a folder

        loc.fixedRoot = false;
        loc.firstClus = found.clus;
    }
    return true;
}

// Place an entry set in a directory, growing it when there is no room.
bool insertEntries( const Volume& v, const DirLoc& loc, QByteArray& dir, const QByteArray& entries )
{
    const int slotCount = entries.size()/32;
    int at = findFreeSlots( dir, slotCount );

    if( at < 0 )
    {
        // Continue from the end-of-directory marker, never from the start of a
        // freshly added cluster: a gap of 0x00 hides everything after it.
        const int tail = endOfDirOffset( dir );
        while( tail + 32*slotCount > dir.size() )
            if( !growDir( v, loc, dir ) ) return false;
        at = tail;
    }
    dir.replace( at, entries.size(), entries );
    return true;
}

// Long-name entries (when 8.3 can't hold the name) plus the 8.3 entry itself.
QByteArray buildEntries( const QByteArray& dir, const QString& name, quint8 attr,
                         quint32 clus, quint32 size )
{
    QString base, ext;
    bool needsLfn = false;
    toShortName( name, base, ext, needsLfn );
    const QByteArray name11 = uniqueName11( dir, base, ext, needsLfn );

    QByteArray entries;
    if( needsLfn ) entries = makeLfnEntries( name, name11 );
    entries.append( makeDirEntry( name11, attr, clus, size ) );
    return entries;
}

// Names the explorer must not create or rename to: they would break the volume
// or escape the directory.
bool badName( const QString& name )
{
    return name.isEmpty() || name == "." || name == ".."
        || name.contains('/') || name.contains('\\');
}

} // namespace

// ---------------------------------------------------------------- creating ---

bool SdFat::createImage( const QString& path, qint64 sizeBytes, QString* error )
{
    auto fail = [ error, path ]( const QString& msg )->bool
    {
        if( error ) *error = msg;
        qDebug() << "SdFat::createImage:" << path << msg;
        return false;
    };

    if( sizeBytes < 4*1024*1024 || sizeBytes > 1024LL*1024*1024 )
        return fail("card size must be between 4 MB and 1 GB");
    if( sizeBytes % (512*1024) )
        return fail("card size must be a multiple of 512 KB");

    const quint32 totalSectors = sizeBytes/SEC_SIZE;
    const quint32 partStart    = 2048;                 // 1 MB aligned, as real cards are
    const quint32 partSectors  = totalSectors - partStart;
    const quint32 rootEntries  = 512;
    const quint32 rootDirSecs  = rootEntries*32/SEC_SIZE;

    // FAT16 is only defined between 4085 and 65524 clusters. Take the smallest
    // cluster that lands comfortably inside that window: too few clusters is
    // FAT12 territory, too many is FAT32, and drivers pick the type by count.
    quint32 secPerClus = 0, fatSecs = 0;
    for( quint32 spc : { 1u, 2u, 4u, 8u, 16u, 32u, 64u } )
    {
        const quint32 avail = partSectors - (1 + rootDirSecs);   // reserved = 1 sector
        const quint32 div   = 256*spc + 2;                       // 2 FATs, 512 B sectors
        const quint32 fsz   = (avail + div - 1)/div;
        if( partSectors <= 1 + rootDirSecs + 2*fsz ) continue;
        const quint32 count = (partSectors - (1 + rootDirSecs + 2*fsz))/spc;
        if( count < 4200 || count > 60000 ) continue;
        secPerClus = spc;
        fatSecs    = fsz;
        break;
    }
    if( !secPerClus ) return fail("no valid FAT16 geometry for this card size");

    QFile f( path );
    // NewOnly: never overwrite an existing file, it may be someone's card.
    if( !f.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
        return fail("cannot create image: "+f.errorString() );

    // --- MBR: one primary FAT16 partition -----------------------------------
    QByteArray mbr( SEC_SIZE, '\0' );
    uchar* p = (uchar*)mbr.data();
    uchar* e = p + 0x1BE;
    e[0] = 0x00;                                  // not bootable
    e[1] = 0x01; e[2] = 0x01; e[3] = 0x00;        // CHS first (drivers read the LBA fields)
    e[4] = 0x06;                                  // type: FAT16
    e[5] = 0xFE; e[6] = 0xFF; e[7] = 0xFF;        // CHS last
    wr32( e+ 8, partStart );
    wr32( e+12, partSectors );
    p[0x1FE] = 0x55; p[0x1FF] = 0xAA;
    f.write( mbr );
    writeZeros( f, partStart-1 );

    // --- Volume boot record / BPB -------------------------------------------
    QByteArray bs( SEC_SIZE, '\0' );
    p = (uchar*)bs.data();
    p[0] = 0xEB; p[1] = 0x3C; p[2] = 0x90;        // jump, as every BPB starts
    memcpy( p+0x03, "MSWIN4.1", 8 );
    wr16( p+0x0B, SEC_SIZE );
    p[0x0D] = (uchar)secPerClus;
    wr16( p+0x0E, 1 );                            // reserved sectors
    p[0x10] = 2;                                  // number of FATs
    wr16( p+0x11, (quint16)rootEntries );
    wr16( p+0x13, partSectors > 0xFFFF ? 0 : (quint16)partSectors );
    p[0x15] = 0xF8;                               // media: fixed disk
    wr16( p+0x16, (quint16)fatSecs );
    wr16( p+0x18, 63 );                           // sectors per track
    wr16( p+0x1A, 255 );                          // heads
    wr32( p+0x1C, partStart );                    // hidden sectors
    wr32( p+0x20, partSectors > 0xFFFF ? partSectors : 0 );
    p[0x24] = 0x80;                               // drive number
    p[0x26] = 0x29;                               // extended boot signature
    wr32( p+0x27, 0x53494D55 );                   // volume id
    memcpy( p+0x2B, "SIMULIDE   ", 11 );          // volume label
    memcpy( p+0x36, "FAT16   ", 8 );
    p[0x1FE] = 0x55; p[0x1FF] = 0xAA;
    f.write( bs );

    // --- both FATs: entry 0 = media descriptor, entry 1 = end of chain -------
    QByteArray fat( SEC_SIZE, '\0' );
    p = (uchar*)fat.data();
    p[0] = 0xF8; p[1] = 0xFF; p[2] = 0xFF; p[3] = 0xFF;
    for( int i=0; i<2; ++i ){
        f.write( fat );
        writeZeros( f, fatSecs-1 );
    }

    // --- root directory: volume label only -----------------------------------
    QByteArray root( SEC_SIZE, '\0' );
    p = (uchar*)root.data();
    memcpy( p, "SIMULIDE   ", 11 );
    p[11] = 0x08;                                 // ATTR_VOLUME_ID
    f.write( root );
    writeZeros( f, rootDirSecs-1 );

    // The data region is all zeros: let the filesystem extend the file instead
    // of writing tens of MB of nothing.
    const bool ok = f.resize( sizeBytes );
    f.close();
    if( !ok ) return fail("cannot size image to "+QString::number( sizeBytes )+" bytes");

    return true;
}

// ---------------------------------------------------------------- extracting ---

QVector<SdFat::Entry> SdFat::extractFiles( QIODevice* img )
{
    QVector<Entry> out;
    if( !img || !img->isReadable() || !img->isOpen() ) return out;

    Volume v;
    if( !parseVolume( img, v ) ) return out;

    qint64 budget = 256LL*1024*1024;   // a corrupt image must not eat all memory
    QSet<quint32> seenDirs;
    walkDir( v, rootDirData( v ), "", 0, out, budget, seenDirs );

    return out;
}

bool SdFat::addFile( QIODevice* img, const QString& dirPath, const QString& name,
                     const QByteArray& data, QString* error )
{
    auto fail = [ error ]( const QString& msg )->bool
    {
        if( error ) *error = msg;
        qDebug() << "SdFat::addFile:" << msg;
        return false;
    };

    if( !img || !img->isOpen() || !img->isWritable() ) return fail("card image is not writable");

    const QString fileName = QFileInfo( name ).fileName();   // never a path
    if( badName( fileName ) ) return fail("invalid file name");

    Volume v;
    if( !parseVolume( img, v ) ) return fail("card is not a FAT volume this build can write");

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return fail("folder not found: "+dirPath );

    QByteArray dir = readDir( v, loc );
    if( dir.isEmpty() ) return fail("cannot read the card directory");

    FoundEntry old;                          // replace a file of the same name
    if( findEntry( v, dir, fileName, old ) )
    {
        if( old.attr & 0x10 ) return fail("a folder named \""+fileName+"\" already exists");
        if( old.clus >= 2 ) freeChain( v, old.clus );
        markDeleted( dir, old );
    }

    const quint32 clusBytes = v.spc*v.bps;
    const quint32 needed    = (data.size() + clusBytes - 1)/clusBytes;

    const QVector<quint32> chain = findFreeClusters( v, needed );
    if( needed && chain.isEmpty() )
        return fail("not enough free space on the card for "+fileName );

    // Claim the data clusters in the FAT before anything else looks for free
    // space: growing the directory below searches again, and would otherwise be
    // handed the very clusters this file is about to use.
    if( !chain.isEmpty() )
    {
        if( !linkChain( v, chain ) ) return fail("cannot update the FAT");
        if( !writeChain( v, chain, data ) ){
            freeChain( v, chain.first() );
            return fail("cannot write file data");
        }
    }

    const QByteArray entries = buildEntries( dir, fileName, 0x20,
                                             chain.isEmpty() ? 0 : chain.first(), data.size() );
    if( !insertEntries( v, loc, dir, entries ) ){
        if( !chain.isEmpty() ) freeChain( v, chain.first() );   // don't leak the data clusters
        return fail("the folder is full");
    }
    if( !writeDir( v, loc, dir ) ){
        if( !chain.isEmpty() ) freeChain( v, chain.first() );
        return fail("cannot update the folder");
    }

    invalidateFsInfo( v );

    return true;
}

bool SdFat::makeDir( QIODevice* img, const QString& dirPath, const QString& name, QString* error )
{
    auto fail = [ error ]( const QString& msg )->bool
    {
        if( error ) *error = msg;
        qDebug() << "SdFat::makeDir:" << msg;
        return false;
    };

    if( !img || !img->isOpen() || !img->isWritable() ) return fail("card image is not writable");
    if( badName( name ) ) return fail("invalid folder name");

    Volume v;
    if( !parseVolume( img, v ) ) return fail("card is not a FAT volume this build can write");

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return fail("folder not found: "+dirPath );

    QByteArray dir = readDir( v, loc );
    if( dir.isEmpty() ) return fail("cannot read the card directory");

    FoundEntry clash;
    if( findEntry( v, dir, name, clash ) ) return fail("\""+name+"\" already exists");

    const QVector<quint32> clus = findFreeClusters( v, 1 );
    if( clus.isEmpty() ) return fail("not enough free space on the card");
    if( !linkChain( v, clus ) ) return fail("cannot update the FAT");

    // A directory starts with "." and "..". ".." holds the parent's first
    // cluster, and is 0 when the parent is the root — on every FAT type.
    const bool parentIsRoot = loc.fixedRoot || (v.fatType == 32 && loc.firstClus == v.rootClus);
    QByteArray content( v.spc*v.bps, '\0' );
    content.replace(  0, 32, makeDirEntry( makeName11( ".", ""), 0x10, clus.first(), 0 ) );
    content.replace( 32, 32, makeDirEntry( makeName11("..", ""), 0x10,
                                           parentIsRoot ? 0 : loc.firstClus, 0 ) );

    if( !writeChain( v, clus, content ) ){
        freeChain( v, clus.first() );
        return fail("cannot write the new folder");
    }

    const QByteArray entries = buildEntries( dir, name, 0x10, clus.first(), 0 );
    if( !insertEntries( v, loc, dir, entries ) ){
        freeChain( v, clus.first() );
        return fail("the folder is full");
    }
    if( !writeDir( v, loc, dir ) ){
        freeChain( v, clus.first() );
        return fail("cannot update the folder");
    }

    invalidateFsInfo( v );

    return true;
}

bool SdFat::renameEntry( QIODevice* img, const QString& dirPath, const QString& oldName,
                         const QString& newName, QString* error )
{
    auto fail = [ error ]( const QString& msg )->bool
    {
        if( error ) *error = msg;
        qDebug() << "SdFat::renameEntry:" << msg;
        return false;
    };

    if( !img || !img->isOpen() || !img->isWritable() ) return fail("card image is not writable");
    if( badName( newName ) ) return fail("invalid name");

    Volume v;
    if( !parseVolume( img, v ) ) return fail("card is not a FAT volume this build can write");

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return fail("folder not found: "+dirPath );

    QByteArray dir = readDir( v, loc );
    FoundEntry found;
    if( !findEntry( v, dir, oldName, found ) ) return fail("\""+oldName+"\" not found");

    if( newName.compare( oldName, Qt::CaseInsensitive ) != 0 )
    {
        FoundEntry clash;
        if( findEntry( v, dir, newName, clash ) ) return fail("\""+newName+"\" already exists");
    }

    // Only the parent's entries change: the file's clusters, and a folder's own
    // "." / ".." entries, stay exactly as they are.
    markDeleted( dir, found );

    const QByteArray entries = buildEntries( dir, newName, found.attr, found.clus, found.size );
    if( !insertEntries( v, loc, dir, entries ) ) return fail("the folder is full");
    if( !writeDir( v, loc, dir ) )               return fail("cannot update the folder");

    return true;
}

bool SdFat::removeEntry( QIODevice* img, const QString& dirPath, const QString& name, QString* error )
{
    auto fail = [ error ]( const QString& msg )->bool
    {
        if( error ) *error = msg;
        qDebug() << "SdFat::removeEntry:" << msg;
        return false;
    };

    if( !img || !img->isOpen() || !img->isWritable() ) return fail("card image is not writable");

    Volume v;
    if( !parseVolume( img, v ) ) return fail("card is not a FAT volume this build can write");

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return fail("folder not found: "+dirPath );

    QByteArray dir = readDir( v, loc );
    FoundEntry found;
    if( !findEntry( v, dir, name, found ) ) return fail("\""+name+"\" not found");

    // A folder goes with everything in it: free the children first, then the
    // folder's own clusters, then its entry in the parent.
    if( (found.attr & 0x10) && found.clus >= 2 )
        if( !deleteChildren( v, found.clus, 0 ) ) return fail("cannot delete the contents of \""+name+"\"");

    if( found.clus >= 2 ) freeChain( v, found.clus );
    markDeleted( dir, found );
    if( !writeDir( v, loc, dir ) ) return fail("cannot update the folder");

    invalidateFsInfo( v );
    return true;
}

QVector<SdFat::DirEntry> SdFat::listDir( QIODevice* img, const QString& dirPath, bool* ok )
{
    QVector<DirEntry> out;
    if( ok ) *ok = false;
    if( !img || !img->isOpen() || !img->isReadable() ) return out;

    Volume v;
    if( !parseVolume( img, v ) ) return out;

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return out;

    const QByteArray dir = readDir( v, loc );
    QString lfn;

    for( int off=0; off+32 <= dir.size(); off += 32 )
    {
        const uchar* e = (const uchar*)dir.constData() + off;
        if( e[0] == 0x00 ) break;
        if( e[0] == 0xE5 ){ lfn.clear(); continue; }

        const quint8 attr = e[11];
        if( (attr & 0x0F) == 0x0F ){ lfn.prepend( lfnChunk( e ) ); continue; }
        if( attr & 0x08 ){ lfn.clear(); continue; }          // volume label

        QString name = lfn.isEmpty() ? shortName( e ) : lfn;
        lfn.clear();
        if( name.isEmpty() || name == "." || name == ".." ) continue;

        DirEntry entry;
        entry.name  = name;
        entry.isDir = attr & 0x10;
        entry.size  = rd32( e+28 );
        out.append( entry );
    }
    if( ok ) *ok = true;
    return out;
}

QByteArray SdFat::readFile( QIODevice* img, const QString& filePath, bool* ok )
{
    QByteArray out;
    if( ok ) *ok = false;
    if( !img || !img->isOpen() || !img->isReadable() ) return out;

    Volume v;
    if( !parseVolume( img, v ) ) return out;

    const int slash       = filePath.lastIndexOf('/');
    const QString dirPath = (slash > 0) ? filePath.left( slash ) : QString();
    const QString name    = filePath.mid( slash+1 );

    DirLoc loc;
    if( !findDirPath( v, dirPath, loc ) ) return out;

    FoundEntry found;
    if( !findEntry( v, readDir( v, loc ), name, found ) ) return out;
    if( found.attr & 0x10 ) return out;                      // a folder

    if( found.clus >= 2 ) out = readChain( v, found.clus, found.size );
    if( ok ) *ok = true;

    return out;
}

bool SdFat::isEmpty( QIODevice* img )
{
    if( !img || !img->isReadable() || !img->isOpen() ) return true;

    Volume v;
    if( !parseVolume( img, v ) ) return true;

    const QByteArray root = rootDirData( v );
    for( int off=0; off+32 <= root.size(); off += 32 )
    {
        const uchar* e = (const uchar*)root.constData() + off;
        if( e[0] == 0x00 ) break;
        if( e[0] == 0xE5 ) continue;
        const quint8 attr = e[11];
        if( (attr & 0x0F) == 0x0F ) continue;   // long name fragment
        if( attr & 0x08 ) continue;             // volume label
        if( shortName( e ).isEmpty() ) continue;
        return false;
    }
    return true;
}

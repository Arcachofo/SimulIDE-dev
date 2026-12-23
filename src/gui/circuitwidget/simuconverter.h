/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QString>
#include <QStringList>
#include <QHash>
#include <QVector>
#include <QXmlStreamAttributes>

// Converts old .simu circuits (SimulIDE 0.1 to 0.5) to current file format.
// All knowledge about the old format is here: Circuit only sees current format.

class SimuConverter
{
    public:
        SimuConverter();

        QString convert( const QString &doc );       // Returns empty string on error
        QString error() { return m_error; }
        QStringList dropped() { return m_dropped; }  // Items that can't be converted

 static QString newType( const QString &type );
 static QString newId( const QString &type, QString id );

    private:
        typedef QHash<QString, QString> props_t;

        struct item_t{
            QString type;     // Old type
            QString oldId;
            QString newId;
            props_t props;
            props_t mainProps; // Properties of the Main Component in a Subcircuit
        };

        props_t getProps( const QXmlStreamAttributes &attributes );

        QString convertHeader( const props_t &props );
        QString convertComp( const item_t &item );
        QString convertConnector( const item_t &item );

        QString newPinId( const QString &pinId );
        QString pinName( const item_t &item, const QString &oldPin );

        void renameProps( const QString &type, props_t &props );
        void addUnits( props_t &props );

        QString position( const item_t &item );
        QString writeProps( const QString &type, const props_t &props );
        QString propStr( const QString &name, QString value );

        bool m_ver05;                 // File created by version 0.5
        QString m_error;
        QStringList m_dropped;
        QVector<item_t> m_items;
        QHash<QString, int> m_itemMap; // Old Id to item index

 static const QHash<QString, QString> m_units;     // Unit of the values in old files
 static const QHash<QString, QString> m_mainProp;  // Property shown in value label
 static const QStringList m_firstProps;            // Properties creating Pins must be set first
};

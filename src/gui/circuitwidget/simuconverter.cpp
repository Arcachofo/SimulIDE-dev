/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QTransform>
#include <QSet>
#include <cmath>

#include "simuconverter.h"

// Values in .simu files have no unit, but current properties use a default one (MΩ, mA, kHz...)
// if the unit is missing, so units must be always written.
const QHash<QString, QString> SimuConverter::m_units = {
    {"Input_High_V","V"}, {"Input_Low_V" ,"V"}, {"Input_Imped" ,"Ω"},
    {"Out_High_V"  ,"V"}, {"Out_Low_V"   ,"V"}, {"Out_Imped"   ,"Ω"},
    {"Tpd_ps"     ,"ps"}, {"Tr_ps"      ,"ps"}, {"Tf_ps"      ,"ps"},
    {"Voltage"     ,"V"}, {"Vref"        ,"V"}, {"Threshold"   ,"V"},
    {"Volt_Pos"    ,"V"}, {"Volt_Neg"    ,"V"}, {"Volt_Nominal","V"},
    {"BrkDownV"    ,"V"}, {"Semi_Ampli"  ,"V"}, {"Mid_Volt"    ,"V"},
    {"Value_Volt"  ,"V"}, {"Value_Amp"   ,"A"}, {"Filter"      ,"V"},
    {"TresholdR"   ,"V"}, {"TresholdF"   ,"V"},
    {"IOn"         ,"A"}, {"IOff"        ,"A"}, {"MaxCurrent"  ,"A"},
    {"Resistance"  ,"Ω"}, {"Impedance"   ,"Ω"}, {"Rcoil"       ,"Ω"},
    {"RDSon"       ,"Ω"}, {"R0"          ,"Ω"}, {"R1"          ,"Ω"},
    {"R25"         ,"Ω"}, {"Value_Ohm"   ,"Ω"},
    {"Min_Resistance","Ω"}, {"Max_Resistance","Ω"},
    {"Capacitance" ,"F"}, {"Inductance"  ,"H"}, {"Freq"       ,"Hz"},
    {"Lux"       ,"Lux"}, {"Min_Lux"   ,"Lux"}, {"Max_Lux"   ,"Lux"},
    {"Force_N"     ,"N"}, {"Min_Force_N" ,"N"}, {"Max_Force_N" ,"N"},
    {"Temp"       ,"ºC"}, {"Min_Temp"   ,"ºC"}, {"Max_Temp"   ,"ºC"},
    {"Ref_Temp"   ,"ºC"}
};

const QHash<QString, QString> SimuConverter::m_mainProp = {
    {"Resistor"      ,"Resistance" }, {"ResistorDip"   ,"Resistance" },
    {"Potentiometer" ,"Resistance" }, {"Stepper"       ,"Resistance" },
    {"DcMotor"       ,"Resistance" }, {"VarResistor"   ,"Value_Ohm"  },
    {"Capacitor"     ,"Capacitance"}, {"elCapacitor"   ,"Capacitance"},
    {"Inductor"      ,"Inductance" }, {"Rail"          ,"Voltage"    },
    {"Fixed Voltage" ,"Voltage"    }, {"Clock"         ,"Voltage"    },
    {"Battery"       ,"Voltage"    }, {"WaveGen"       ,"Semi_Ampli" },
    {"Voltage Source","MaxValue"   }, {"Current Source","MaxValue"   },
    {"LDR"           ,"Lux"        }, {"Termistor"     ,"Temp"       },
    {"RTD"           ,"Temp"       }, {"Strain"        ,"Force_N"    }
};

const QStringList SimuConverter::m_firstProps = {
    "Logic_Symbol", "SubcType", "Package_File", "Rows", "Cols", "Size", "NumDisplays",
    "Num_Bits", "Num_Inputs", "Num_Outputs", "_16_Bits", "Address_Bits", "Data_Bits",
    "Channels", "Trigger", "Tristate", "Pin_SET", "Power_Pins", "Poles", "DT",
    "Min_Resistance", "Max_Resistance", "Min_Lux", "Max_Lux", "Min_Temp", "Max_Temp",
    "Min_Force_N", "Max_Force_N", "Resistance", "MaxValue", "Mid_Volt", "Voltage",
    "Color", "Threshold", "Persistent", "Size_bytes"
};

SimuConverter::SimuConverter()
{
    m_ver05 = false;
}

QString SimuConverter::convert( const QString &doc )
{
    m_error.clear();
    m_dropped.clear();
    m_items.clear();
    m_itemMap.clear();

    static const QSet<QString> oldWidgets = { "Plotter", "SerialPort", "SerialTerm" };

    QString header;
    QXmlStreamReader reader( doc );

    while( !reader.atEnd() )
    {
        reader.readNext();
        if( !reader.isStartElement() ) continue;

        if( reader.name() == QLatin1String("circuit") )
            header = convertHeader( getProps( reader.attributes() ) );

        else if( reader.name() == QLatin1String("mainCompProps") )
        {
            if( !m_items.isEmpty() ) m_items.last().mainProps = getProps( reader.attributes() );
        }
        else if( reader.name() == QLatin1String("item") )
        {
            item_t item;
            item.props = getProps( reader.attributes() );
            item.type  = item.props.take("itemtype");
            item.oldId = item.props.take("objectName");
            if( item.oldId.isEmpty() ) item.oldId = item.props.take("CircId"); // Last 0.5 versions
            if( item.type.isEmpty() ) continue;

            if( oldWidgets.contains( item.type ) ) // These were windows, not Components with Pins
            {
                if( item.props.value("visible") != "false" ) m_dropped.append( item.oldId );
                continue;
            }
            item.newId = newId( item.type, item.oldId );
            if( item.type != "Connector" ) m_itemMap[item.oldId] = m_items.size();
            m_items.append( item );
        }
    }
    if( reader.hasError() )
        m_error = QString("%1:%2 %3").arg( reader.lineNumber() ).arg( reader.columnNumber() ).arg( reader.errorString() );
    else if( header.isEmpty() )
        m_error = "<circuit> not found";
    if( !m_error.isEmpty() ) return "";

    // Connectors need all their Components already created
    QString packages, components, connectors;
    for( const item_t &item : m_items )
    {
        if     ( item.type == "Connector" ) connectors += convertConnector( item );
        else if( item.type == "Package"   ) packages   += convertComp( item );
        else                                components += convertComp( item );
    }
    return header+packages+components+connectors+"\n</circuit>\n";
}

SimuConverter::props_t SimuConverter::getProps( const QXmlStreamAttributes &attributes )
{
    props_t props;
    for( const QXmlStreamAttribute &a : attributes ) props[a.name().toString()] = a.value().toString();
    return props;
}

QString SimuConverter::convertHeader( const props_t &props )
{
    m_ver05 = props.value("type").endsWith("0.5");

    QString header = "<circuit ";
    if( props.contains("stepSize") )  // Last 0.5 versions: same units as current ones
    {
        for( QString name : {"stepSize","stepsPS","NLsteps"} )
            if( props.contains( name ) ) header += propStr( name, props.value( name ) );
    }else{
        double stepNs = 1000;
        double speed  = props.value("speed").toDouble();
        if( speed > 1e6 ) stepNs = 1e9/speed;

        double ns = props.value("Simu_Step_nS").toDouble();
        if( ns > 0 ) stepNs = ns;

        double stepsPS = 1e9/stepNs;  // 100% speed
        double percent = props.value("Speed_per").toDouble();
        double sps     = props.value("Speed_sps").toDouble();
        if     ( percent > 0 && percent < 100 ) stepsPS *= percent/100;
        else if( percent <= 0 && sps > 0 && sps < stepsPS ) stepsPS = sps;

        header += propStr("stepSize", QString::number( qMax( 1LL, std::llround( stepNs*1000 ) ) ) );
        header += propStr("stepsPS" , QString::number( qMax( 1LL, std::llround( stepsPS ) ) ) );
    }
    header += propStr("animate", props.value("animate") == "1" ? "1" : "0" );
    return header+">\n";
}

QString SimuConverter::newType( const QString &type )
{
    if( type == "Termistor" ) return "Thermistor";
    if( type == "Arduino"   ) return "Subcircuit";
    if( type == "AVR" || type == "PIC" ) return "MCU";
    return type;
}

QString SimuConverter::newId( const QString &type, QString id )
{
    if( type == "Arduino" ) // "Arduino Uno-1", "Duemilanove (m168)-1"
        id.remove("Arduino ").remove(" (m168)");
    else if( type == "AVR" || type == "PIC" || type == "MCU" )
    {
        int index = id.lastIndexOf("-");
        QString device = id.left( index );
        QString number = (index < 0) ? "" : id.mid( index );

        if( device.startsWith("atmega") || device.startsWith("attiny") ) device.remove( 0, 2 );
        else if( device.startsWith("pic") )
        {
            device = "p"+device.mid( 3 ).toUpper();         // pic16f886 to p16F886
            if( device.endsWith("A") ) device.chop( 1 );    // Only base devices available
        }
        id = device+number;
    }
    else id.replace("7-Seg", "7 Seg"); // Only the last "-" should be a separator
    return id;
}

QString SimuConverter::position( const item_t &item )
{
    QPointF pos( item.props.value("x").toDouble(), item.props.value("y").toDouble() );

    if( !m_ver05 && ( item.type == "Voltage Source" || item.type == "Current Source" ) ) // Pin moved in 0.5: keep it in place
    {
        QTransform t;
        t.rotate( item.props.value("rotation").toDouble() );
        t.scale( item.props.value("hflip", "1").toInt(), item.props.value("vflip", "1").toInt() );
        pos -= t.map( QPointF( 12, 16 ) );
    }
    return QString::number( qRound( pos.x() ) )+","+QString::number( qRound( pos.y() ) );
}

QString SimuConverter::convertComp( const item_t &item )
{
    QString str = "\n<item "+propStr("itemtype", newType( item.type ) )+propStr("CircId", item.newId );

    if( item.type == "Node" ) return str+propStr("Pos", position( item ) )+"/>\n";

    props_t props = item.props;
    str += propStr("mainComp", props.value("mainComp") == "true" ? "true" : "false" );
    str += propStr("Show_id" , props.value("Show_id" ) == "true" ? "true" : "false" );
    str += propStr("Pos"     , position( item ) );
    str += propStr("rotation", QString::number( props.value("rotation").toDouble() ) );
    bool flip = props.value("hflip") == "-1";
    if( item.type == "Tunnel" && props.value("Rotated") == "true" ) flip = !flip; // Same as flipped
    str += propStr("hflip"   , flip ? "-1" : "1" );
    str += propStr("vflip"   , props.value("vflip") == "-1" ? "-1" : "1" );
    if( !props.value("id").isEmpty() ) str += propStr("label", props.value("id") );

    if( props.contains("labelx") )
        str += propStr("idLabPos", props.value("labelx")+","+props.value("labely") )
              +propStr("labelrot", props.value("labelrot", "0") );

    if( props.contains("valLabelx") )
        str += propStr("valLabPos", props.value("valLabelx")+","+props.value("valLabely") )
              +propStr("valLabRot", props.value("valLabRot", "0") );

    QPointF boardPos( props.value("boardPos").section(",",0,0).toDouble()
                    , props.value("boardPos").section(",",1,1).toDouble() );
    if( props.contains("boardPos") && boardPos.x() > -1e5 && boardPos.y() > -1e5 ) // -1e6: not in Board
    {
        double rot = props.value("boardRot").toDouble();
        str += propStr("boardPos", QString::number( boardPos.x() )+","+QString::number( boardPos.y() ) );
        str += propStr("boardRot", (std::isfinite( rot ) && rot > -1e5) ? QString::number( rot ) : "0" );
    }

    if( m_mainProp.contains( item.type ) ) // Show value label
    {
        bool show = false;
        bool found = false;
        for( QString name : {"Show_Val","Show_res","Show_Volt","Show_Cap","Show_Ind","Show_Amp"} )
        {
            if( !props.contains( name ) ) continue;
            found = true;
            if( props.value( name ) == "true" ) show = true;
        }
        if( found ) str += propStr("ShowProp", show ? m_mainProp.value( item.type ) : "" );
    }
    props_t mainProps = item.mainProps;
    if( item.type == "Arduino" )   // Arduino was a Micro, now it is a Subcircuit with a Micro inside
    {
        mainProps = props;
        props.clear();
    }
    renameProps( item.type, props );
    addUnits( props );
    str += writeProps( item.type, props )+"/>\n";

    if( !mainProps.isEmpty() )
    {
        renameProps( item.type == "Arduino" ? "MCU" : "", mainProps );
        addUnits( mainProps );
        mainProps.remove("Logic_Symbol");
        QString main = writeProps( "", mainProps );
        if( !main.isEmpty() ) str += "<mainCompProps "+main+"/>\n";
    }
    return str;
}

void SimuConverter::renameProps( const QString &type, props_t &props )
{
    auto rename = [&props]( QString oldName, QString newName ){
        if( !props.contains( oldName ) ) return;
        QString value = props.take( oldName );
        if( !props.contains( newName ) ) props[newName] = value;
    };
    auto toEnum = [&props]( QString name, QStringList values ){
        if( !props.contains( name ) ) return;
        bool ok;
        int i = props.value( name ).toInt( &ok );
        if( !ok ) return;                         // Already a name
        if( i >= 0 && i < values.size() ) props[name] = values.at( i );
        else                              props.remove( name );
    };

    // Properties already converted, not existing or with no meaning in current version
    static const QStringList remove = {
        "id","x","y","mainComp","Show_id","rotation","hflip","vflip","labelx","labely","labelrot"
       ,"valLabelx","valLabely","valLabRot","boardPos","boardRot","circPos","circRot"
       ,"Show_Val","Show_res","Show_Volt","Show_Cap","Show_Ind","Show_Amp"
       ,"BC_diode","PlotterCh","Quality","Rotated","Uid","BoardId","varList","Init_gdb"
       ,"Ser_Port","Ser_Monitor","Auto_PcLink","PcLink_Port","PcLink_Command"
    };
    for( QString name : remove ) props.remove( name );
    if( type != "Package" && type != "Tunnel" ) props.remove("Name");

    rename("threshold"   , "Threshold");
    rename("text"        , "Text");
    rename("program"     , "Program");
    rename("tristate"    , "Tristate");
    rename("Volts"       , "Voltage");
    rename("Duty_Square" , "Duty");
    rename("S_R_Inverted", "Reset_Inverted");
    rename("InvertOuts"  , "Inverted");
    rename("Zener_Volt"  , "BrkDownV");
    rename("Show_volt"   , "ShowVolt");
    rename("Detents"     , "Steps");

    if( props.contains("Propagation_Delay_ns") )
    {
        double ns = props.take("Propagation_Delay_ns").toDouble();
        if( !props.contains("Tpd_ps") ) props["Tpd_ps"] = QString::number( ns*1000 );
    }
    if( props.contains("Mhz") ) props["Frequency"] = props.take("Mhz")+" MHz";

    if( props.contains("eeprom") ) // Don't write erased eeprom
    {
        bool empty = true;
        for( QString val : props.value("eeprom").split(",") )
            if( !val.isEmpty() && val != "255" && val != "0" ) { empty = false; break; }
        if( empty ) props.remove("eeprom");
    }

    if( type == "Diode" )
    {
        if( props.value("BrkDownV").toDouble() <= 0 ) props.remove("BrkDownV"); // Not a Zener
    }
    else if( type == "BJT" ) props.remove("Threshold"); // It was a different model
    else if( type == "opAmp" )
    {
        if( props.value("Out_Imped").toDouble() < 1e-6 ) props.remove("Out_Imped");
    }
    else if( type == "Ssd1306" || type == "I2CRam" || type == "I2CToParallel" )
    {
        if( props.value("Frequency").toDouble() <= 0 ) props.remove("Frequency");
    }
    else if( type == "Clock" || type == "WaveGen" )
    {
        rename("Out", "Running");
        if( type == "WaveGen" && props.contains("Voltage") )
        {
            QString mult = props.value("Unit").trimmed().startsWith("m") ? "m" : "";
            double semi  = props.take("Voltage").toDouble()/2;
            double base  = props.take("Volt_Base").toDouble();
            double scale = mult.isEmpty() ? 1 : 1e-3;
            props["Semi_Ampli"] = QString::number( semi )+" "+mult+"V";
            props["Mid_Volt"]   = QString::number( base+semi*scale );
            props.remove("Unit");
        }
    }
    else if( type == "Voltage Source" || type == "Current Source" )
    {
        // "Value" is present in some old files, but version 0.4.14 already ignored it
        props.remove("Value");
        rename( type == "Voltage Source" ? "Voltage" : "Current", "MaxValue");
    }
    else if( type == "Oscope" || type == "LAnalizer" )
    {
        double scale = m_ver05 ? 1 : 1000; // Times were in ns before 0.5

        if( props.contains("TimeDiv") )   { props["TimDiv"] = props.take("TimeDiv"); props.remove("hTick"); }
        else if( !props.value("hTick").isEmpty() ) props["TimDiv"] = QString::number( props.take("hTick").toDouble()*scale, 'f', 0 );

        rename("TimePos", "TimPos");
        if( props.contains("TimPos") )
        {
            QStringList list = props.value("TimPos").split(",");
            for( QString &val : list ) val = QString::number( val.toDouble()*scale, 'f', 0 );
            props["TimPos"] = list.join(",");
        }
        rename("vTick", "VolDiv");
        if( props.contains("vTick1") && !props.contains("VolDiv") ) // Old Oscope with 2 channels
        {
            props["VolDiv"] = props.value("vTick1")+","+props.value("vTick2")+",1,1";
            props["VolPos"] = props.value("vPos1", "0")+","+props.value("vPos2", "0")+",0,0";
        }
        if( props.contains("Treshold") ) props["TresholdR"] = props["TresholdF"] = props.take("Treshold");

        static const QStringList keep = { "Filter","Trigger","AutoSC","Tracks","HideCh","TimDiv","TimPos"
                                        , "VolDiv","VolPos","Conds","Tunnels","TresholdR","TresholdF"
                                        , "Basic_X","Basic_Y" };
        for( QString name : props.keys() ) if( !keep.contains( name ) ) props.remove( name );
        return;
    }

    toEnum("Trigger"  , {"None","Clock","Enable"} );
    toEnum("Wave_Type", {"Sine","Saw","Triangle","Square","Random"} );
    toEnum("SubcType" , {"None","Logic","Board","Shield"} );
    if( type == "Ssd1306") toEnum("Color", {"White","Blue","Yellow"} );
    else                   toEnum("Color", {"Yellow","Red","Green","Blue","Orange","Purple"} );
}

void SimuConverter::addUnits( props_t &props )
{
    QString unit = props.take("Unit").remove(" ").replace("u","µ"); // Applies to only one property

    if( !unit.isEmpty() )
    {
        for( QString name : {"Resistance","Capacitance","Inductance","Voltage","MaxValue"} )
        {
            if( !props.contains( name ) ) continue;
            props[name] = QString::number( props.value( name ).toDouble(), 'g', 10 )+" "+unit;
            break;
        }
    }
    for( auto it = props.begin(); it != props.end(); ++it )
    {
        if( !m_units.contains( it.key() ) || it.value().contains(" ") ) continue;

        it.value() = QString::number( it.value().toDouble(), 'g', 10 )+" "+m_units.value( it.key() );
    }
}

QString SimuConverter::writeProps( const QString &type, const props_t &props )
{
    QString str;
    for( const QString &name : m_firstProps )
        if( props.contains( name ) ) str += propStr( name, props.value( name ) );

    QStringList names = props.keys();
    names.sort();
    for( const QString &name : names )
    {
        if( m_firstProps.contains( name ) ) continue;
        QString value = props.value( name );
        if( value == "nan" || value == "inf" || value == "-inf") continue;
        str += propStr( name, value );
    }
    return str;
}

QString SimuConverter::propStr( const QString &name, QString value )
{
    value.replace("\r","").replace("\n","&#xa;").replace("\"","&#x22;"); // One line per item
    return name+"=\""+value+"\" ";
}

QString SimuConverter::convertConnector( const item_t &item )
{
    QStringList points = item.props.value("pointList").split(",");
    if( points.size() < 4 || points.size()%2 ) return "";

    return "\n<item "+propStr("itemtype"  , "Connector")
                     +propStr("startpinid", newPinId( item.props.value("startpinid") ) )
                     +propStr("endpinid"  , newPinId( item.props.value("endpinid") ) )
                     +propStr("pointList" , points.join(",") )+"/>\n";
}

QString SimuConverter::newPinId( const QString &pinId )
{
    int index = pinId.lastIndexOf("-"); // Component and Pin ids can contain "-"
    while( index > 0 )
    {
        int i = m_itemMap.value( pinId.left( index ), -1 );
        if( i >= 0 )
        {
            const item_t &item = m_items.at( i );
            return item.newId+"-"+pinName( item, pinId.mid( index+1 ) );
        }
        index = pinId.lastIndexOf("-", index-1 );
    }
    index = pinId.lastIndexOf("PORT"); // Some 0.5 files have no separator: mega328-1PORTB5
    if( index > 0 )
    {
        int i = m_itemMap.value( pinId.left( index ), -1 );
        if( i >= 0 ) return m_items.at( i ).newId+"-"+pinId.mid( index );
    }
    return pinId;
}

QString SimuConverter::pinName( const item_t &item, const QString &oldPin )
{
    QString pin = oldPin;

    if( pin.startsWith("ePin-") || pin.startsWith("Pin-") )
    {
        pin = pin.mid( pin.indexOf("-")+1 );

        if( pin == "outEnable")
        {
            if( item.type == "BcdTo7S" || item.type == "BcdToDec" || item.type == "Demux") return "in4";
            if( item.type == "Mux"      ) return "in11";
            if( item.type == "DecToBcd" ) return "in15";
            return "Pin_outEnable";
        }
        if( pin == "clock" || pin == "inputEnable")
        {
            if( item.type == "FlipFlopJK") return "in4";
            if( item.type == "FlipFlopD" ) return "in3";
            if( item.type == "Counter"   ) return "in0";
            if( item.type == "I2CRam"    ) return "in1";
            return "Pin_clock";
        }
        if( pin.startsWith("input") ) // Version 0.1
        {
            int number = pin.mid( 5 ).toInt();
            if( item.type == "Counter") number++;                 // Clock was not included
            if( item.type == "I2CRam" && number > 0 ) number++;
            if( item.type == "Memory")                            // Control Pins were the first ones
            {
                if( number == 0 ) return "Pin_We";
                if( number == 1 ) return "Pin_Cs";
                number -= 2;
            }
            pin = "in"+QString::number( number );
        }
        else if( pin.startsWith("output") )
        {
            int number = pin.mid( 6 ).toInt();
            if( item.type == "ADC") number = item.props.value("Num_Bits","8").toInt()-1-number; // Order was reversed
            pin = "out"+QString::number( number );
        }
        else return "Pin_"+pin;
    }
    if( item.type == "Buffer" || item.type.endsWith(" Gate") )
    {
        if( pin == "out0" ) return "out";
    }
    else if( item.type == "LatchD" )
    {
        if( pin == "Pin_inputEnable") return "Pin_clock";
    }
    else if( item.type == "Push" )
    {
        if( pin == "lnod") return "pinP0";
        if( pin == "rnod") return "switch0pinN";
    }
    else if( item.type == "RelaySPST" )
    {
        if( pin == "lPin" || pin == "rPin") return "inductor-"+pin;
    }
    else if( item.type == "Oscope" )
    {
        if( pin == "PinP") return "Pin0";
        if( pin == "PinN") return "PinG";
    }
    else if( item.type == "FullAdder" )
    {
        if( pin == "in0" ) return "in11";
        if( pin == "in1" ) return "in12";
        if( pin == "in2" ) return "ci";
        if( pin == "out0") return "out11";
        if( pin == "out1") return "co";
    }
    else if( item.type == "Bus" ) // Version 0.1
    {
        if( pin == "out") return "ePin0";
        if( pin.startsWith("in") ) return "ePin"+QString::number( pin.mid( 2 ).toInt()+1 );
    }
    else if( item.type == "ResistorDip" )
    {
        if( pin.endsWith("-pinP") || pin.endsWith("-pinN") ) // resistor3-pinN to resistor3-ePin7
        {
            QString res = pin.left( pin.size()-5 );
            int number = res.mid( 8 ).toInt()*2 + (pin.endsWith("N") ? 1 : 0);
            return res+"-ePin"+QString::number( number );
        }
    }
    else if( item.type == "AVR" || item.type == "PIC" || item.type == "MCU" )
    {
        static const QRegularExpression avrPin("^P([A-L])([0-7])$");
        static const QRegularExpression picPin("^(R|G)([A-GP])([0-7])$");
        QRegularExpressionMatch match = item.newId.startsWith("p") ? picPin.match( pin ) : avrPin.match( pin );
        if( match.hasMatch() ) return "PORT"+pin.mid( 1 );
    }
    else if( item.type == "DAC" ) { if( pin == "out") return "out0"; }
    else if( item.type == "ADC" ) { if( pin == "in" ) return "in0"; }
    else if( item.type == "Arduino" )
    {
        if( pin == "V3V") return "3V3";

        if( item.newId.startsWith("Mega") )
        {
            static const QHash<QString, QString> mega = []{
                QStringList ports = QString( // Digital pins 0 to 53
                    "PE0 PE1 PE4 PE5 PG5 PE3 PH3 PH4 PH5 PH6 PB4 PB5 PB6 PB7 PJ1 PJ0 PH1 PH0 "
                    "PD3 PD2 PD1 PD0 PA0 PA1 PA2 PA3 PA4 PA5 PA6 PA7 PC7 PC6 PC5 PC4 PC3 PC2 "
                    "PC1 PC0 PD7 PG2 PG1 PG0 PL7 PL6 PL5 PL4 PL3 PL2 PL1 PL0 PB3 PB2 PB1 PB0").split(" ");
                QHash<QString, QString> map;
                for( int i=0; i<ports.size(); ++i ) map[ports.at(i)] = QString::number( i );
                for( int i=0; i<8; ++i )
                {
                    map["PF"+QString::number( i )] = "A"+QString::number( i );
                    map["PK"+QString::number( i )] = "A"+QString::number( i+8 );
                }
                map["V5V1"] = "5V00"; map["V5V2"] = "5V01"; map["V5V3"] = "5V02";
                return map;
            }();
            return mega.value( pin, pin );
        }
        if( pin == "V5V") return "5V0";

        if( item.newId.startsWith("Duemilanove") )
        {
            if( pin == "GND0") return "GND2";
            if( pin == "GND1") return "GND0";
            if( pin == "GND2") return "GND1";
        }
        if( pin.size() == 3 && pin.at(0) == 'P' )
        {
            int number = pin.mid( 2 ).toInt();
            if( pin.at(1) == 'D' ) return QString::number( number );
            if( pin.at(1) == 'B' ) return QString::number( number+8 );
            if( pin.at(1) == 'C' ) return "A"+QString::number( number );
        }
    }
    return pin;
}

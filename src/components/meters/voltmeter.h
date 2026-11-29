/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "meter.h"

class LibraryItem;

class Voltimeter : public Meter
{
public:
    Voltimeter( QString type, QString id );
    ~Voltimeter();

    static Component* construct( QString type, QString id );
    static LibraryItem *libraryItem();

    void initialize() override;
    void stamp() override;
    void voltChanged() override;
    void updateStep() override;

    //double liveValue() override;

    QString mode() { return m_acMode ? "AC" : "DC"; }
    void setMode( QString m );

    //QString annunciator() override { return m_acMode ? "AC" : "DC"; }

private:
    // Instantaneous pin-to-pin voltage, straight off the nodes.
    double instantValue();

    // Closes the interval that started at m_lastTime: folds the voltage that
    // held over it into the integrals, then re-samples the pins and tests
    // for a crossing that would end the measurement window.
    void accumulate( uint64_t now );

    // Turns the integrals gathered over [m_winStart, now] into a reading and
    // reopens the period-aligned window at now.
    void closeWindow( uint64_t now );

    // Mean, or RMS of the AC component, from a pair of integrals over span.
    double reading( double accum, double accumSq, double span );

    bool m_acMode;        // false: DC (mean), true: AC (RMS of the AC component)

    double   m_lastVolt;  // voltage in force since m_lastTime
    uint64_t m_lastTime;  // circTime of the last sample

    // Period-aligned window: reset only at crossings, never at frame
    // boundaries, or a wave slower than one frame would never stay aligned
    // long enough to complete a period.
    double   m_accum;     // integral of V.dt   over the window [V*ps]
    double   m_accumSq;   // integral of V^2.dt over the window [V^2*ps]
    double   m_vMin;      // signal extremes within the window, for the range
    double   m_vMax;
    uint64_t m_winStart;  // circTime the current window opened

    // Frame window: the fallback reading for a signal with no periodicity
    // to sync to, which has to stay responsive rather than aligned.
    double   m_fAccum;
    double   m_fAccumSq;
    double   m_fMin;
    double   m_fMax;
    uint64_t m_fStart;

    // Period tracking. The window is closed on a rising crossing of m_ref so
    // that it spans whole periods of the measured signal — see updateStep().
    double   m_ref;       // level the signal is tested against
    double   m_hyst;      // dead band around m_ref, from the last window's swing
    bool     m_above;     // which side of the band the signal was on
    bool     m_synced;    // a first crossing has been seen: the window is aligned
    uint64_t m_lastCross; // circTime of the last rising crossing
    uint64_t m_period;    // time between the last two rising crossings

    // Reading published by the last aligned window
    bool     m_haveRead;
    bool     m_firstWindow;
    double   m_reading;
    double   m_readRange;

    // Shortest window worth publishing (50 ms): sets how many periods a fast
    // signal is integrated over, and caps the display rate for a slow one.
    static constexpr uint64_t minWindow = 50000000000ULL;
};

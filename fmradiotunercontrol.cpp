/*
  Copyright (C) 2026 Jolla Mobile Ltd
  All rights reserved.

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public
  License along with this library; if not, write to the Free Software
  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
*/

#include "fmradiotunercontrol.h"

QT_BEGIN_NAMESPACE

FMRadioTunerControl::FMRadioTunerControl(QObject *parent, FMRadioMtkControl *ctrl)
   : QRadioTunerControl(parent), m_control(ctrl)
{
    connect(m_control, &FMRadioMtkControl::stateChanged,
            this, &FMRadioTunerControl::stateChanged);
    connect(m_control, &FMRadioMtkControl::bandChanged,
            this, &FMRadioTunerControl::bandChanged);
    connect(m_control, &FMRadioMtkControl::frequencyChanged,
            this, &FMRadioTunerControl::frequencyChanged);
    connect(m_control, &FMRadioMtkControl::stereoStatusChanged,
            this, &FMRadioTunerControl::stereoStatusChanged);
    connect(m_control, &FMRadioMtkControl::searchingChanged,
            this, &FMRadioTunerControl::searchingChanged);
    connect(m_control, &FMRadioMtkControl::signalStrengthChanged,
            this, &FMRadioTunerControl::signalStrengthChanged);
    connect(m_control, &FMRadioMtkControl::volumeChanged,
            this, &FMRadioTunerControl::volumeChanged);
    connect(m_control, &FMRadioMtkControl::mutedChanged,
            this, &FMRadioTunerControl::mutedChanged);
    connect(m_control, &FMRadioMtkControl::tunerErrorChanged,
            this, &FMRadioTunerControl::error);
    connect(m_control, &FMRadioMtkControl::stationFound,
            this, &FMRadioTunerControl::stationFound);
    connect(m_control, &FMRadioMtkControl::antennaConnectedChanged,
            this, &FMRadioTunerControl::antennaConnectedChanged);

}

FMRadioTunerControl::~FMRadioTunerControl()
{
}

QRadioTuner::State FMRadioTunerControl::state() const
{
    return m_control->tunerState();
}

QRadioTuner::Band FMRadioTunerControl::band() const
{
    return m_control->band();
}

void FMRadioTunerControl::setBand(QRadioTuner::Band b)
{
    m_control->setBand(b);
}

bool FMRadioTunerControl::isBandSupported(QRadioTuner::Band b) const
{
    return m_control->isBandSupported(b);
}

int FMRadioTunerControl::frequency() const
{
    return m_control->frequency();
}

int FMRadioTunerControl::frequencyStep(QRadioTuner::Band b) const
{
    int step = 0;

    if (b == QRadioTuner::FM)
        step = 100000; // 100kHz steps
    else if (b == QRadioTuner::LW)
        step = 1000; // 1kHz steps
    else if (b == QRadioTuner::AM)
        step = 1000; // 1kHz steps
    else if (b == QRadioTuner::SW)
        step = 500; // 500Hz steps

    return step;
}

QPair<int,int> FMRadioTunerControl::frequencyRange(QRadioTuner::Band b) const
{
    if (b == QRadioTuner::AM)
        return qMakePair<int,int>(520000,1710000);
    else if (b == QRadioTuner::FM)
        return qMakePair<int,int>(87500000,108000000);
    else if (b == QRadioTuner::SW)
        return qMakePair<int,int>(1711111,30000000);
    else if (b == QRadioTuner::LW)
        return qMakePair<int,int>(148500,283500);

    return qMakePair<int,int>(0,0);
}

void FMRadioTunerControl::setFrequency(int frequency)
{
    m_control->setFrequency(frequency);
}

bool FMRadioTunerControl::isStereo() const
{
    return m_control->isStereo();
}

QRadioTuner::StereoMode FMRadioTunerControl::stereoMode() const
{
    return m_control->stereoMode();
}

void FMRadioTunerControl::setStereoMode(QRadioTuner::StereoMode mode)
{
    m_control->setStereoMode(mode);
}

int FMRadioTunerControl::signalStrength() const
{
    return m_control->signalStrength();
}

int FMRadioTunerControl::volume() const
{
    return m_control->volume();
}

void FMRadioTunerControl::setVolume(int)
{
}

bool FMRadioTunerControl::isMuted() const
{
    return m_control->isMuted();
}

void FMRadioTunerControl::setMuted(bool muted)
{
    m_control->setMuted(muted);
}

bool FMRadioTunerControl::isSearching() const
{
    return m_control->isSearching();
}

bool FMRadioTunerControl::isAntennaConnected() const
{
    return m_control->isAntennaConnected();
}

void FMRadioTunerControl::searchForward()
{
    m_control->searchForward();
}

void FMRadioTunerControl::searchBackward()
{
    m_control->searchBackward();
}

void FMRadioTunerControl::searchAllStations(QRadioTuner::SearchMode searchMode)
{
    m_control->searchAllStations(searchMode);
}

void FMRadioTunerControl::cancelSearch()
{
    m_control->cancelSearch();
}

void FMRadioTunerControl::start()
{
    m_control->start();
}

void FMRadioTunerControl::stop()
{
    m_control->stop();
}

QRadioTuner::Error FMRadioTunerControl::error() const
{
    return m_control->tunerError();
}

QString FMRadioTunerControl::errorString() const
{
    return m_control->tunerErrorString();
}

QT_END_NAMESPACE

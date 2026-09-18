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

#include "fmradiodatacontrol.h"

QT_BEGIN_NAMESPACE

FMRadioDataControl::FMRadioDataControl(QObject *parent, FMRadioMtkControl *ctrl)
   : QRadioDataControl(parent), m_control(ctrl)
{
    connect(m_control, &FMRadioMtkControl::stationIdChanged,
            this, &FMRadioDataControl::stationIdChanged);
    connect(m_control, &FMRadioMtkControl::programTypeChanged,
            this, &FMRadioDataControl::programTypeChanged);
    connect(m_control, &FMRadioMtkControl::programTypeNameChanged,
            this, &FMRadioDataControl::programTypeNameChanged);
    connect(m_control, &FMRadioMtkControl::stationNameChanged,
            this, &FMRadioDataControl::stationNameChanged);
    connect(m_control, &FMRadioMtkControl::radioTextChanged,
            this, &FMRadioDataControl::radioTextChanged);
    connect(m_control, &FMRadioMtkControl::alternativeFrequenciesEnabledChanged,
            this, &FMRadioDataControl::alternativeFrequenciesEnabledChanged);
    connect(m_control, &FMRadioMtkControl::dataErrorChanged,
            this, &FMRadioDataControl::error);
}

FMRadioDataControl::~FMRadioDataControl()
{
}

QMultimedia::AvailabilityStatus FMRadioDataControl::availability() const
{
    return m_control->rdsAvailability();
}

QString FMRadioDataControl::stationId() const
{
    return m_control->stationId();
}

QRadioData::ProgramType FMRadioDataControl::programType() const
{
    return m_control->programType();
}

QString FMRadioDataControl::programTypeName() const
{
    return m_control->programTypeName();
}

QString FMRadioDataControl::stationName() const
{
    return m_control->stationName();
}

QString FMRadioDataControl::radioText() const
{
    return m_control->radioText();
}

void FMRadioDataControl::setAlternativeFrequenciesEnabled(bool enabled)
{
    return m_control->setAlternativeFrequenciesEnabled(enabled);
}

bool FMRadioDataControl::isAlternativeFrequenciesEnabled() const
{
    return m_control->isAlternativeFrequenciesEnabled();
}

QRadioData::Error FMRadioDataControl::error() const
{
    return m_control->rdsError();
}

QString FMRadioDataControl::errorString() const
{
    return m_control->rdsErrorString();
}

QT_END_NAMESPACE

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

#ifndef __FMRADIOMTKCONTROL_H
#define __FMRADIOMTKCONTROL_H

#include <QRadioTuner>
#include <QRadioData>
#include <QTimer>
#include <QThread>
#include <QAtomicInt>
#include <QObject>
#include <QList>

struct fm_softmute_tune_t;

class MtkWorkerThread: public QThread
{
    Q_OBJECT

public:
    MtkWorkerThread(QObject *control);
    ~MtkWorkerThread();

    void setQuit();

protected:
    void run();

signals:
    void fileDescriptorOpen(int fd);
    void stationIdChanged(const QString &stationId);
    void programTypeChanged(unsigned int programType);
    void programTypeNameChanged(const QString & programTypeName);
    void stationNameChanged(const QString &stationName);
    void radioTextChanged(const QString &radioText);

private:
    void getEvents();

    QObject *m_control;
    int m_fd;
    QAtomicInt m_quit;
};

class FMRadioMtkControl : public QObject
{
    Q_OBJECT
public:
    FMRadioMtkControl();
    ~FMRadioMtkControl();

    bool isTunerAvailable() const;

    QRadioTuner::State tunerState() const;

    QRadioTuner::Band band() const;
    void setBand(QRadioTuner::Band b);
    bool isBandSupported(QRadioTuner::Band b) const;

    int frequency() const;
    void setFrequency(int frequency);

    bool isStereo() const;
    QRadioTuner::StereoMode stereoMode() const;
    void setStereoMode(QRadioTuner::StereoMode mode);

    int signalStrength() const;

    int volume() const;
    void setVolume(int volume);

    bool isMuted() const;
    void setMuted(bool muted);

    bool isSearching() const;

    bool isAntennaConnected() const;

    void searchForward();
    void searchBackward();
    void searchAllStations(QRadioTuner::SearchMode searchMode = QRadioTuner::SearchFast);
    void cancelSearch();

    void start();
    void stop();

    QRadioTuner::Error tunerError() const;
    QString tunerErrorString() const;

    QMultimedia::AvailabilityStatus rdsAvailability() const;

    QString stationId() const;
    QRadioData::ProgramType programType() const;
    QString programTypeName() const;
    QString stationName() const;
    QString radioText() const;
    void setAlternativeFrequenciesEnabled(bool enabled);
    bool isAlternativeFrequenciesEnabled() const;

    QRadioData::Error rdsError() const;
    QString rdsErrorString() const;

signals:
    void stateChanged(QRadioTuner::State state);
    void bandChanged(QRadioTuner::Band band);
    void frequencyChanged(int frequency);
    bool stereoStatusChanged(bool stereo);
    void searchingChanged(bool searching);
    void signalStrengthChanged(int signalStrength);
    void volumeChanged(int volume);
    void mutedChanged(bool muted);
    void tunerErrorChanged(QRadioTuner::Error err);
    void stationFound(int frequency, QString stationId);
    void antennaConnectedChanged(bool connectionStatus);

    void stationIdChanged(QString stationId);
    void programTypeChanged(QRadioData::ProgramType programType);
    void programTypeNameChanged(const QString &programTypeName);
    void stationNameChanged(const QString &stationName);
    void radioTextChanged(const QString &radioText);
    void alternativeFrequenciesEnabledChanged(bool enabled);
    void dataErrorChanged(QRadioData::Error err);

    void seekComplete();
    void tuneSuccessful();

private slots:
    void handleFileDescriptorOpen(int fd);
    void search();
    void continueSearch();
    void handleTuneSuccessful();
    void handleSeekComplete();
    void handleStationIdChanged(const QString &stationId);
    void handleProgramTypeChanged(unsigned int programType);
    void handleStationNameChanged(const QString &stationName);
    void handleRadioTextChanged(const QString &radioText);

private:
    MtkWorkerThread *m_workerThread;

    int m_fd;

    bool m_muted;
    QRadioTuner::StereoMode m_stereoMode;
    bool m_stereo;
    bool m_low;
    bool m_tunerAvailable;
    int  m_signalStrength;
    bool m_scanning;
    bool m_inSearch;
    bool m_forward;
    QRadioTuner::Band m_currentBand;
    int m_freqMin;
    int m_freqMax;
    int m_pendingFreq;
    int m_currentFreq;
    QTimer* m_timer;
    QRadioTuner::SearchMode m_searchMode;
    int m_searchStartFreq;
    int m_searchStartMute;
    int m_searchPreviousFreq;
    bool m_searchAll;
    int m_seekSpace;

    bool m_rdsError;
    QString m_stationId;
    QRadioData::ProgramType m_programType;
    QString m_programTypeName;
    QString m_stationName;
    QString m_radioText;

    void clear();
    void initRadio();
    bool seekTune(fm_softmute_tune_t *curFreq);
    bool checkNeighboringFrequencies(fm_softmute_tune_t *curFreq);
    bool doSeek();
    void doSearch(bool forward);
    void tunerAvailable(bool available);
    QRadioData::ProgramType programTypeValue(int rdsStandard, unsigned int type);
    QString programTypeNameString(int rdsStandard, QRadioData::ProgramType type);
};


#endif // __FMRADIOMTKCONTROL_H

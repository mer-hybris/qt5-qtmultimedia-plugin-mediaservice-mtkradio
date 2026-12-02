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

#include "fmradiomtkcontrol.h"
#include "mtkradio-commands.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>

#include <sys/stat.h>
#include <fcntl.h>

#include <stdio.h>
#include <errno.h>
#include <unistd.h>

#include <sys/ioctl.h>

static QString cconv = QString("áàéèíìóòúùÑÇŞß¡Ĳâäêëîïôöûüñçşğıĳªα©‰Ğěňőπ€£$←↑→↓º¹²³±İńűμ¿÷°¼½¾§ÁÀÉÈÍÌÓÒÚÙŘČŠŽÐĿÂÄÊËÎÏÔÖÛÜřčšžđŀÃÅÆŒŷÝÕØÞŊŔĆŚŹŦðãåæœŵýõøþŋŕćśźŧ ");

static void cconvert(QString *str) {
    int len = str->length();
    int i;
    for (i = 0; i < len; ++i) {
        if (str->at(i).toLatin1() > 0x7f) {
            str->replace(i, 1, cconv.at(str->at(i).toLatin1()-128));
        }
    }
}

FMRadioMtkControl::FMRadioMtkControl()
    : QObject(),
      m_workerThread(0),
      m_fd(-1),
      m_muted(false),
      m_stereoMode(QRadioTuner::Auto),
      m_stereo(false),
      m_low(false),
      m_tunerAvailable(false),
      m_signalStrength(0),
      m_scanning(false),
      m_inSearch(false),
      m_forward(false),
      m_currentBand(QRadioTuner::FM),
      m_freqMin(FM_FREQ_MIN),
      m_freqMax(FM_FREQ_MAX),
      m_pendingFreq(0),
      m_currentFreq(0),
      m_searchMode(QRadioTuner::SearchFast),
      m_searchStartFreq(0),
      m_searchStartMute(false),
      m_searchPreviousFreq(0),
      m_searchAll(false),
      m_seekSpace(FM_SPACE_DEFAULT),
      m_rdsError(false),
      m_programType(QRadioData::Undefined)
{
    qDebug("Create FM Radio MediaTek Control");
    m_timer = new QTimer(this);
    m_timer->setInterval(2000);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &FMRadioMtkControl::search);
}

FMRadioMtkControl::~FMRadioMtkControl()
{
    stop();
    delete m_timer;
}

void FMRadioMtkControl::initRadio()
{
    if (m_workerThread)
        return;

    qDebug("Initialize radio");

    connect(this, &FMRadioMtkControl::seekComplete,
            this, &FMRadioMtkControl::handleSeekComplete);
    connect(this, &FMRadioMtkControl::tuneSuccessful,
            this, &FMRadioMtkControl::handleTuneSuccessful);

    m_workerThread = new MtkWorkerThread(this);
    connect(m_workerThread, &MtkWorkerThread::fileDescriptorOpen,
            this, &FMRadioMtkControl::handleFileDescriptorOpen,
            Qt::BlockingQueuedConnection);
    connect(m_workerThread, &MtkWorkerThread::stationIdChanged,
            this, &FMRadioMtkControl::handleStationIdChanged);
    connect(m_workerThread, &MtkWorkerThread::stationNameChanged,
            this, &FMRadioMtkControl::handleStationNameChanged);
    connect(m_workerThread, &MtkWorkerThread::programTypeChanged,
            this, &FMRadioMtkControl::handleProgramTypeChanged);
    connect(m_workerThread, &MtkWorkerThread::radioTextChanged,
            this, &FMRadioMtkControl::handleRadioTextChanged);

    m_workerThread->start();
}

bool FMRadioMtkControl::isTunerAvailable() const
{
    return m_tunerAvailable;
}

QRadioTuner::State FMRadioMtkControl::tunerState() const
{
    return m_tunerAvailable ? QRadioTuner::ActiveState : QRadioTuner::StoppedState;
}

QRadioTuner::Band FMRadioMtkControl::band() const
{
    return m_currentBand;
}

void FMRadioMtkControl::setBand(QRadioTuner::Band b)
{
    if (m_freqMin <= 87500000 && m_freqMax >= 108000000 && b == QRadioTuner::FM) {
        // FM 87.5 to 108.0 MHz, except Japan 76-90 MHz
        m_currentBand = (QRadioTuner::Band)b;
        emit bandChanged(m_currentBand);
    }
}

bool FMRadioMtkControl::isBandSupported(QRadioTuner::Band b) const
{
    QRadioTuner::Band bnd = (QRadioTuner::Band)b;
    switch (bnd) {
        case QRadioTuner::FM:
            return true;
            break;
        default:
            return false;
    }
    return false;
}

int FMRadioMtkControl::frequency() const
{
    return m_currentFreq ? m_currentFreq
                         : (m_pendingFreq ? m_pendingFreq : m_freqMin);
}

void FMRadioMtkControl::setFrequency(int frequency)
{
    int f = frequency;

    if (frequency < m_freqMin)
        f = m_freqMax;
    if (frequency > m_freqMax)
        f = m_freqMin;

    if (m_tunerAvailable) {
        struct fm_tune_param param;
        param.band = FM_BAND_UE;
        param.deemphasis = 0;
        param.err = 0;
        param.freq = f/10000;
        param.hilo = FM_AUTO_HILO_OFF;
        param.space = FM_SEEK_SPACE;

        if (ioctl(m_fd, FM_IOCTL_TUNE, &param) == 0) {
            clear();
            m_currentFreq = f;
            emit frequencyChanged(m_currentFreq);
            int signal = signalStrength();
            if (m_signalStrength != signal) {
                m_signalStrength = signal;
                emit signalStrengthChanged(m_signalStrength);
            }
        }
    } else {
        m_pendingFreq = frequency;
    }
}

void FMRadioMtkControl::clear()
{
    if (!m_radioText.isEmpty()) {
        m_radioText.clear();
        emit radioTextChanged(m_radioText);
    }
    if (!m_stationName.isEmpty()) {
        m_stationName.clear();
        emit stationNameChanged(m_stationName);
    }
    if (m_programType != QRadioData::Undefined) {
        m_programType = QRadioData::Undefined;
        emit programTypeChanged(m_programType);
    }
    if (!m_programTypeName.isEmpty()) {
        m_programTypeName.clear();
        emit programTypeNameChanged(m_programTypeName);
    }
    if (!m_stationId.isEmpty()) {
        m_stationId.clear();
        emit stationIdChanged(m_stationId);
    }
}

bool FMRadioMtkControl::isStereo() const
{
    return m_stereo;
}

QRadioTuner::StereoMode FMRadioMtkControl::stereoMode() const
{
    return m_stereoMode;
}

void FMRadioMtkControl::setStereoMode(QRadioTuner::StereoMode mode)
{
    m_stereoMode = mode;

    if (!m_tunerAvailable)
        return;

    int32_t stereo = 1;

    if (m_stereoMode == QRadioTuner::ForceMono)
        stereo = 0;

    if (ioctl(m_fd, FM_IOCTL_SETMONOSTERO, &stereo)) {
        qWarning("Setting stereo mode failed");
    }
}

int FMRadioMtkControl::signalStrength() const
{
    if (!m_tunerAvailable)
        return 0;

    int32_t value;

    if (ioctl(m_fd, FM_IOCTL_GETRSSI, &value) == 0) {
        // percentage signal strength, FIXME
        return value*100/255;
    }
    return 0;
}

int FMRadioMtkControl::volume() const
{
    return 0;
}

void FMRadioMtkControl::setVolume(int)
{
}

bool FMRadioMtkControl::isMuted() const
{
    return m_muted;
}

void FMRadioMtkControl::setMuted(bool muted)
{
    if (m_fd > 0) {
        int32_t value = muted ? 1 : 0;
        if (ioctl(m_fd, FM_IOCTL_MUTE, &value) == 0) {
            this->m_muted = muted;
            emit mutedChanged(this->m_muted);
        }
    }
}

bool FMRadioMtkControl::isSearching() const
{
    return m_scanning;
}

bool FMRadioMtkControl::seekTune(fm_softmute_tune_t *curFreq)
{
    if (!m_scanning)
        return false;

    if (ioctl(m_fd, FM_IOCTL_SOFT_MUTE_TUNE, curFreq)) {
        curFreq->valid = false;
        return true;
    }

    if (curFreq->valid) {
        fm_desense_check_t param = { .freq = curFreq->freq,
                                     .rssi = curFreq->rssi };
        if (ioctl(m_fd, FM_IOCTL_DESENSE_CHECK, &param) == 1) {
            curFreq->valid = false;
        }
    }
    return true;
}

bool FMRadioMtkControl::checkNeighboringFrequencies(fm_softmute_tune_t *curFreq)
{
    int i = 0;
    fm_softmute_tune_t freq;
    freq.freq = curFreq->freq;
    for (i=0; i < 2; i++) {
        if (m_forward) {
            if (freq.freq + 10 > m_freqMax / 10000)
                break;
            freq.freq += 10;
        } else {
             if (freq.freq - 10 < m_freqMin / 10000)
                break;
            freq.freq -= 10;
        }

        if (seekTune(&freq)) {
            if (freq.valid) {
                if (freq.rssi > curFreq->rssi) {
                    curFreq->freq = freq.freq;
                    curFreq->rssi = freq.rssi;
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

bool FMRadioMtkControl::doSeek()
{
    const int bandMin = m_freqMin / 10000;
    const int bandMax = m_freqMax / 10000;
    const int maxSteps = (bandMax - bandMin) / 10 + 1;

    fm_softmute_tune_t curFreq;
    curFreq.freq = frequency() / 10000;

    bool initialFrequency = m_searchAll && (m_currentFreq == m_freqMin);
    int steps = 0;

    while (steps < maxSteps) {
        if (!(m_searchAll && initialFrequency)) {
            if (m_forward) {
                if (curFreq.freq < bandMin || curFreq.freq + 10 > bandMax) {
                    if (m_searchAll) {
                        m_searchAll = false;
                        setFrequency(m_searchStartFreq);
                        setMuted(m_searchStartMute);
                        return true;
                    }
                    curFreq.freq = bandMin;
                } else {
                    curFreq.freq += 10;
                }
            } else if (curFreq.freq - 10 < bandMin) {
                curFreq.freq = bandMax;
            } else {
                curFreq.freq -= 10;
            }
        } else {
            initialFrequency = false;
        }

        ++steps;

        if (!seekTune(&curFreq))
            return false;

        if (curFreq.valid) {
            checkNeighboringFrequencies(&curFreq);
            if (!m_scanning)
                return false;

            m_currentFreq = curFreq.freq * 10000;
            if (!m_searchAll) {
                setFrequency(m_currentFreq);
                return true;
            }

            if (m_searchMode == QRadioTuner::SearchFast)
                emit stationFound(curFreq.freq * 10000, QString());
            emit tuneSuccessful();
            return false;
        }

        if ((steps % 10) == 0) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            if (!m_scanning)
                return false;
        }
    }

    m_searchAll = false;
    return true;
}

void FMRadioMtkControl::search()
{
    if (m_inSearch)
        return;

    m_inSearch = true;
    m_timer->stop();

    int signal = signalStrength();

    if (m_signalStrength != signal) {
        m_signalStrength = signal;
        emit signalStrengthChanged(m_signalStrength);
    }

    clear();

    if (!m_scanning) {
        m_scanning = true;
        emit searchingChanged(true);
    }

    bool finished = doSeek();
    m_inSearch = false;
    if (finished)
        emit seekComplete();
}

void FMRadioMtkControl::continueSearch()
{
    if (!m_scanning || !m_searchAll)
        return;
    search();
}

void FMRadioMtkControl::handleFileDescriptorOpen(int fd)
{
    m_fd = fd;
    struct fm_tune_param param;

    param.band = FM_BAND_UE;
    param.deemphasis = 0;
    param.err = 0;
    param.freq = frequency() / 10000;
    param.hilo = FM_AUTO_HILO_OFF;
    param.space = m_seekSpace;

    int32_t antenna = 1;
    if (ioctl(m_fd, FM_IOCTL_ANA_SWITCH, &antenna) != 0) {
       qWarning("Ana switch failed");
    }

    if (ioctl(m_fd, FM_IOCTL_POWERUP, &param) == 0) {
        int support = -1;
        if (ioctl(fd, FM_IOCTL_RDS_SUPPORT, &support) == 0) {
            int32_t value = 1;
            qDebug("RDS support %i", support);
            if (ioctl(m_fd, FM_IOCTL_RDS_ONOFF, &value) != 0) {
                qWarning("RDS failed");
            }
        } else {
            qWarning("Failed to check for RDS support");
        }

        qDebug("Radio ready");
        tunerAvailable(true);
    }
}

void FMRadioMtkControl::tunerAvailable(bool available)
{
    if (m_tunerAvailable != available) {
        m_tunerAvailable = available;
        emit stateChanged(m_tunerAvailable ? QRadioTuner::ActiveState : QRadioTuner::StoppedState);

        if (m_tunerAvailable && m_pendingFreq > 0) {
            int f = m_pendingFreq;
            m_pendingFreq = 0;
            setFrequency(f);
        }

        if (m_tunerAvailable && m_stereoMode != QRadioTuner::Auto)
            setStereoMode(m_stereoMode);

        if (!m_tunerAvailable)
            clear();
    }
}

void FMRadioMtkControl::handleTuneSuccessful()
{
    emit frequencyChanged(m_currentFreq);
    int signal = signalStrength();
    if (m_signalStrength != signal) {
        m_signalStrength = signal;
        emit signalStrengthChanged(m_signalStrength);
    }
    if (m_searchMode == QRadioTuner::SearchGetStationId) {
        if (m_searchPreviousFreq <= m_currentFreq) {
            m_searchPreviousFreq = m_currentFreq;
            m_timer->start();
        } else {
            cancelSearch();
            setFrequency(m_searchStartFreq);
        }
    } else if (m_searchAll)
        QTimer::singleShot(0, this, &FMRadioMtkControl::continueSearch);
}

void FMRadioMtkControl::handleSeekComplete()
{
    m_timer->stop();
    m_searchAll = false;
    m_searchMode = QRadioTuner::SearchFast;
    m_scanning = false;
    emit searchingChanged(m_scanning);
}

void FMRadioMtkControl::handleStationIdChanged(const QString &stationId)
{
    if (m_inSearch)
        return;

    if (stationId != m_stationId) {
        m_stationId = stationId;
        emit stationIdChanged(m_stationId);
    }
    if (m_searchMode == QRadioTuner::SearchGetStationId) {
        m_timer->stop();
        emit stationFound(m_currentFreq, m_stationId);
        QTimer::singleShot(0, this, &FMRadioMtkControl::continueSearch);
    }
}

void FMRadioMtkControl::handleProgramTypeChanged(unsigned int programType)
{
    if (m_inSearch)
        return;

    QRadioData::ProgramType type = programTypeValue(0, programType);
    if (type != m_programType) {
        m_programType = type;
        m_programTypeName = programTypeNameString(0, m_programType);
        emit programTypeChanged(m_programType);
        emit programTypeNameChanged(m_programTypeName);
    }
}

void FMRadioMtkControl::handleStationNameChanged(const QString &stationName)
{
    if (m_inSearch)
        return;

    if (stationName != m_stationName) {
        m_stationName = stationName;
        emit stationNameChanged(m_stationName);
    }
}

void FMRadioMtkControl::handleRadioTextChanged(const QString &radioText)
{
    if (m_inSearch)
        return;

    if (radioText != m_radioText) {
        m_radioText = radioText;
        emit radioTextChanged(m_radioText);
    }
}

bool FMRadioMtkControl::isAntennaConnected() const
{
    return true;
}

void FMRadioMtkControl::doSearch(bool forward)
{
    if (!m_tunerAvailable)
        return;

    if (m_scanning) {
        cancelSearch();
        return;
    }
    m_forward = forward;

    search();
}

void FMRadioMtkControl::searchForward()
{
    doSearch(true);
}

void FMRadioMtkControl::searchBackward()
{
    doSearch(false);
}

void FMRadioMtkControl::searchAllStations(QRadioTuner::SearchMode searchMode)
{
    if (!m_tunerAvailable)
        return;

    m_searchAll = true;
    m_searchMode = searchMode;
    m_searchStartFreq = m_currentFreq;
    m_searchStartMute = m_muted;
    setMuted(true);
    m_forward = true;
    m_currentFreq = m_freqMin;
    m_searchPreviousFreq = m_freqMin;

    search();
}

void FMRadioMtkControl::cancelSearch()
{
    if (!m_tunerAvailable)
        return;

    m_searchMode = QRadioTuner::SearchFast;
    m_timer->stop();
    lseek(m_fd, 0, SEEK_END);
    if (m_searchAll) {
        m_searchAll = false;
        setFrequency(m_searchStartFreq);
        setMuted(m_searchStartMute);
    }
    m_scanning = false;
    emit searchingChanged(m_scanning);
}

void FMRadioMtkControl::start()
{
    initRadio();
}

void FMRadioMtkControl::stop()
{
    tunerAvailable(false);

    if (m_currentFreq > 0)
        m_pendingFreq = m_currentFreq;

    m_currentFreq = 0;

    m_timer->stop();
    if (m_workerThread) {
        m_workerThread->setQuit();

        int32_t value = 1;
        ioctl(m_fd, FM_IOCTL_RDS_ONOFF, &value);

        value = FM_RX;
        ioctl(m_fd, FM_IOCTL_POWERDOWN, &value);

        m_workerThread->wait();
        delete m_workerThread;
        m_workerThread = 0;
    }

    m_fd = -1;

    clear();
}

QRadioTuner::Error FMRadioMtkControl::tunerError() const
{
    if (m_rdsError)
        return QRadioTuner::OpenError;

    return QRadioTuner::NoError;
}

QString FMRadioMtkControl::tunerErrorString() const
{
    return QString();
}

QMultimedia::AvailabilityStatus FMRadioMtkControl::rdsAvailability() const
{
    if (m_tunerAvailable)
        return QMultimedia::Available;
    else
        return QMultimedia::ResourceError;
}

QString FMRadioMtkControl::stationId() const
{
    return m_stationId;
}

QRadioData::ProgramType FMRadioMtkControl::programType() const
{
    return m_programType;
}

QString FMRadioMtkControl::programTypeName() const
{
    return m_programTypeName;
}

QString FMRadioMtkControl::stationName() const
{
    return m_stationName;
}

QString FMRadioMtkControl::radioText() const
{
    return m_radioText;
}

void FMRadioMtkControl::setAlternativeFrequenciesEnabled(bool)
{
}

bool FMRadioMtkControl::isAlternativeFrequenciesEnabled() const
{
    return false;
}

QRadioData::Error FMRadioMtkControl::rdsError() const
{
    if (m_rdsError)
        return QRadioData::OpenError;

    return QRadioData::NoError;
}

QString FMRadioMtkControl::rdsErrorString() const
{
    return QString();
}

QRadioData::ProgramType FMRadioMtkControl::programTypeValue(int rdsStandard, unsigned int type)
{
    unsigned int rbdsTypes[] = {
        0,
        1,
        3,
        4,
        32,
        11,
        33,
        34,
        35,
        36,
        25,
        27,
        37,
        38,
        24,
        39,
        40,
        41,
        42,
        43,
        44,
        45,
        46,
        47,
        0,
        0,
        0,
        0,
        0,
        16,
        30,
        31
      };

    if (rdsStandard == 0)
        return (QRadioData::ProgramType)type;
    else
        return (QRadioData::ProgramType)rbdsTypes[type];
}

QString FMRadioMtkControl::programTypeNameString(int rdsStandard, QRadioData::ProgramType type)
{
    static const char *rbdsTypes[] = {
        QT_TR_NOOP("No program type or undefined"),
        QT_TR_NOOP("News"),
        QT_TR_NOOP("Information"),
        QT_TR_NOOP("Sports"),
        QT_TR_NOOP("Talk"),
        QT_TR_NOOP("Rock"),
        QT_TR_NOOP("Classic rock"),
        QT_TR_NOOP("Adult hits"),
        QT_TR_NOOP("Soft rock"),
        QT_TR_NOOP("Top 40"),
        QT_TR_NOOP("Country"),
        QT_TR_NOOP("Oldies"),
        QT_TR_NOOP("Soft"),
        QT_TR_NOOP("Nostalgia"),
        QT_TR_NOOP("Jazz"),
        QT_TR_NOOP("Classical"),
        QT_TR_NOOP("Rhythm and blues"),
        QT_TR_NOOP("Soft rhythm and blues"),
        QT_TR_NOOP("Language"),
        QT_TR_NOOP("Religious music"),
        QT_TR_NOOP("Religious talk"),
        QT_TR_NOOP("Personality"),
        QT_TR_NOOP("Public"),
        QT_TR_NOOP("College"),
        QT_TR_NOOP("Spanish Talk"),
        QT_TR_NOOP("Spanish Music"),
        QT_TR_NOOP("Hip Hop"),
        QT_TR_NOOP("Unassigned"),
        QT_TR_NOOP("Unassigned"),
        QT_TR_NOOP("Weather"),
        QT_TR_NOOP("Emergency test"),
        QT_TR_NOOP("Emergency")
      };

    static const char *rdsTypes[] = {
        QT_TR_NOOP("No programme type or undefined"),
        QT_TR_NOOP("News"),
        QT_TR_NOOP("Current affairs"),
        QT_TR_NOOP("Information"),
        QT_TR_NOOP("Sport"),
        QT_TR_NOOP("Education"),
        QT_TR_NOOP("Drama"),
        QT_TR_NOOP("Culture"),
        QT_TR_NOOP("Science"),
        QT_TR_NOOP("Varied"),
        QT_TR_NOOP("Pop music"),
        QT_TR_NOOP("Rock music"),
        QT_TR_NOOP("Easy listening"),
        QT_TR_NOOP("Light classical"),
        QT_TR_NOOP("Serious classical"),
        QT_TR_NOOP("Other music"),
        QT_TR_NOOP("Weather"),
        QT_TR_NOOP("Finance"),
        QT_TR_NOOP("Children’s programmes"),
        QT_TR_NOOP("Social affairs"),
        QT_TR_NOOP("Religion"),
        QT_TR_NOOP("Phone-in"),
        QT_TR_NOOP("Travel"),
        QT_TR_NOOP("Leisure"),
        QT_TR_NOOP("Jazz music"),
        QT_TR_NOOP("Country music"),
        QT_TR_NOOP("National music"),
        QT_TR_NOOP("Oldies music"),
        QT_TR_NOOP("Folk music"),
        QT_TR_NOOP("Documentary"),
        QT_TR_NOOP("Alarm test"),
        QT_TR_NOOP("Alarm")
    };

    if (rdsStandard == 0)
        return tr(rdsTypes[type]);
    else
        return tr(rbdsTypes[type]);
}

MtkWorkerThread::MtkWorkerThread(QObject *control)
    : QThread(),
      m_control(control),
      m_fd(-1)
{
}

MtkWorkerThread::~MtkWorkerThread()
{
}

void MtkWorkerThread::setQuit()
{
    m_quit.store(1);
}

void MtkWorkerThread::run()
{
    m_fd = open(FM_DEVICE_NAME, O_RDWR);

    if (m_fd < 0) {
        qCritical() << "Failed to open /dev/fm";
        return;
    }

    // Wait for a while after fd is opened to have v4l driver settle
    usleep(10 * 1000);

    emit fileDescriptorOpen(m_fd);

    while (m_quit.loadAcquire() == 0) {
        getEvents();
    }

    close(m_fd);
    m_fd = -1;
}

void MtkWorkerThread::getEvents()
{
    RDSData_Struct rds;

    if (read(m_fd, &rds, sizeof(RDSData_Struct)) != sizeof(RDSData_Struct)) {
        msleep(500);
        return;
    }

    if (!(rds.event_status & RDS_EVENT_FLAGS)) {
        msleep(500);
        return;
    }

    for (unsigned int i = 1; i < 16; i++) {
        switch (rds.event_status & (1 << i)) {
        case RDS_EVENT_PI_CODE:
            {
            QString stationId = QString("%1").arg(rds.PI);
            emit stationIdChanged(stationId);
            }
            break;
        case RDS_EVENT_PTY_CODE:
            {
            unsigned int programType = rds.PTY;
            emit programTypeChanged(programType);
            }
            break;
        case RDS_EVENT_PROGRAMNAME:
            {
            QString stationName =
                QString::fromLatin1((const char *)&rds.PS_Data.PS[3][0], 8);
            cconvert(&stationName);
            emit stationNameChanged(stationName);
            }
            break;
        case RDS_EVENT_UTCDATETIME:
        case RDS_EVENT_LOCDATETIME:
            break;
        case RDS_EVENT_LAST_RADIOTEXT:
            {
            QString radioText;
            radioText = QString::fromLatin1((const char *)&rds.RT_Data.TextData[3][0], rds.RT_Data.TextLength);
            radioText = radioText.trimmed();
            cconvert(&radioText);
            emit radioTextChanged(radioText);
            }
            break;
        case RDS_EVENT_AF:
        case RDS_EVENT_AF_LIST:
        case RDS_EVENT_AFON_LIST:
        case RDS_EVENT_TAON:
        case RDS_EVENT_TAON_OFF:
        case RDS_EVENT_ECC_CODE:
        case RDS_EVENT_RDS:
        case RDS_EVENT_NO_RDS:
        case RDS_EVENT_RDS_TIMER:
            break;
        default:
            break;
        }
    }
}

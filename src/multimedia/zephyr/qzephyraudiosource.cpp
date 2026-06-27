// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qzephyraudiosource_p.h"
#include <QtMultimedia/private/qaudiohelpers_p.h>
#include <QLoggingCategory>

QT_BEGIN_NAMESPACE

Q_STATIC_LOGGING_CATEGORY(lcZephyrAudioIn, "qt.multimedia.zephyr.input");

extern "C" __attribute__((weak))
int qzephyr_audio_input_open(int sample_rate, int channels, int bits_per_sample);
extern "C" __attribute__((weak))
void qzephyr_audio_input_close(void);
extern "C" __attribute__((weak))
int qzephyr_audio_input_read(void *data, int size);

QZephyrAudioSource::QZephyrAudioSource(QAudioDevice device, const QAudioFormat &format,
                                       QObject *parent)
    : QPlatformAudioSource(std::move(device), format, parent)
{
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &QZephyrAudioSource::readAudio);
}

QZephyrAudioSource::~QZephyrAudioSource()
{
    close();
}

QAudio::State QZephyrAudioSource::state() const
{
    return m_deviceState;
}

void QZephyrAudioSource::start(QIODevice *device)
{
    if (m_deviceState != QAudio::StoppedState)
        close();

    if (!m_pullMode && m_audioSink) {
        delete m_audioSink;
        m_audioSink = nullptr;
    }

    m_pullMode = true;
    m_audioSink = device;
    m_errorState = QAudio::NoError;
    m_deviceState = QAudio::ActiveState;

    if (!open()) {
        m_errorState = QAudio::OpenError;
        m_deviceState = QAudio::StoppedState;
        emit stateChanged(m_deviceState);
        return;
    }

    emit stateChanged(m_deviceState);
}

QIODevice *QZephyrAudioSource::start()
{
    if (m_deviceState != QAudio::StoppedState)
        close();

    if (!m_pullMode && m_audioSink) {
        delete m_audioSink;
        m_audioSink = nullptr;
    }

    m_pullMode = false;
    m_audioSink = new ZephyrInputPrivate(this);
    m_audioSink->open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    m_errorState = QAudio::NoError;
    m_deviceState = QAudio::IdleState;

    if (!open()) {
        delete m_audioSink;
        m_audioSink = nullptr;
        m_errorState = QAudio::OpenError;
        m_deviceState = QAudio::StoppedState;
        emit stateChanged(m_deviceState);
        return nullptr;
    }

    emit stateChanged(m_deviceState);
    return m_audioSink;
}

void QZephyrAudioSource::stop()
{
    if (m_deviceState == QAudio::StoppedState)
        return;
    m_errorState = QAudio::NoError;
    m_deviceState = QAudio::StoppedState;
    close();
    emit stateChanged(m_deviceState);
}

bool QZephyrAudioSource::open()
{
    if (m_opened)
        return true;

    if (!qzephyr_audio_input_open) {
        qCWarning(lcZephyrAudioIn) << "qzephyr_audio_input_open not linked (Stage 2 missing)";
        return false;
    }

    m_needsInt16ToFloat = (m_format.sampleFormat() == QAudioFormat::Float);

    int bitsPerSample;
    switch (m_format.sampleFormat()) {
    case QAudioFormat::Int16:
    case QAudioFormat::Float:
        bitsPerSample = 16;
        break;
    case QAudioFormat::Int32:
        bitsPerSample = 32;
        break;
    case QAudioFormat::UInt8:
        bitsPerSample = 8;
        break;
    default:
        qCWarning(lcZephyrAudioIn) << "Unsupported sample format" << m_format.sampleFormat();
        return false;
    }

    int err = qzephyr_audio_input_open(m_format.sampleRate(), m_format.channelCount(), bitsPerSample);
    if (err < 0) {
        qCWarning(lcZephyrAudioIn) << "qzephyr_audio_input_open failed:" << err;
        return false;
    }

    int bytesPerFrame = m_format.bytesPerFrame();
    int framesPerPeriod = m_format.sampleRate() * m_periodTimeUs / 1000000;
    m_periodSize = framesPerPeriod * bytesPerFrame;
    if (m_bufferSize == 0)
        m_bufferSize = m_periodSize * 4;

    m_audioBuffer = new char[m_bufferSize];
    m_totalFrames = 0;
    m_opened = true;

    m_timer->start(m_periodTimeUs / 1000);

    qCDebug(lcZephyrAudioIn) << "Opened: rate=" << m_format.sampleRate()
                             << "ch=" << m_format.channelCount()
                             << "bits=" << bitsPerSample
                             << "periodSize=" << m_periodSize;
    return true;
}

void QZephyrAudioSource::close()
{
    m_timer->stop();

    if (m_opened) {
        if (qzephyr_audio_input_close)
            qzephyr_audio_input_close();
        delete[] m_audioBuffer;
        m_audioBuffer = nullptr;
        m_opened = false;
    }

    if (!m_pullMode && m_audioSink) {
        delete m_audioSink;
        m_audioSink = nullptr;
    }
}

qint64 QZephyrAudioSource::readChunk(char *data, qint64 maxLen)
{
    if (!m_opened || !qzephyr_audio_input_read)
        return 0;

    int i2sBytes = maxLen;
    if (m_needsInt16ToFloat)
        i2sBytes = maxLen / 2;

    if (m_needsInt16ToFloat) {
        QVarLengthArray<qint16, 2048> int16Buf(i2sBytes / sizeof(qint16));
        int bytesRead = qzephyr_audio_input_read(int16Buf.data(), i2sBytes);
        if (bytesRead > 0) {
            int samples = bytesRead / sizeof(qint16);
            float *floatDst = reinterpret_cast<float *>(data);
            for (int i = 0; i < samples; ++i)
                floatDst[i] = int16Buf[i] / 32768.0f;
            int floatBytes = samples * sizeof(float);
            m_totalFrames += m_format.framesForBytes(floatBytes);
            return floatBytes;
        }
    } else {
        int bytesRead = qzephyr_audio_input_read(data, i2sBytes);
        if (bytesRead > 0) {
            m_totalFrames += m_format.framesForBytes(bytesRead);
            return bytesRead;
        }
    }
    return 0;
}

qsizetype QZephyrAudioSource::bytesReady() const
{
    if (m_deviceState != QAudio::ActiveState && m_deviceState != QAudio::IdleState)
        return 0;
    return m_periodSize;
}

void QZephyrAudioSource::setBufferSize(qsizetype value)
{
    if (m_deviceState == QAudio::StoppedState)
        m_bufferSize = value;
}

qsizetype QZephyrAudioSource::bufferSize() const
{
    return m_bufferSize;
}

qint64 QZephyrAudioSource::processedUSecs() const
{
    if (m_format.sampleRate() == 0)
        return 0;
    return qint64(1000000) * m_totalFrames / m_format.sampleRate();
}

void QZephyrAudioSource::resume()
{
    if (m_deviceState == QAudio::SuspendedState) {
        m_deviceState = m_suspendedInState;
        m_errorState = QAudio::NoError;
        m_suspended = false;
        m_timer->start(m_periodTimeUs / 1000);
        emit stateChanged(m_deviceState);
    }
}

void QZephyrAudioSource::suspend()
{
    if (m_deviceState == QAudio::ActiveState || m_deviceState == QAudio::IdleState) {
        m_suspendedInState = m_deviceState;
        m_timer->stop();
        m_deviceState = QAudio::SuspendedState;
        m_errorState = QAudio::NoError;
        m_suspended = true;
        emit stateChanged(m_deviceState);
    }
}

void QZephyrAudioSource::readAudio()
{
    if (m_deviceState == QAudio::StoppedState || m_deviceState == QAudio::SuspendedState)
        return;

    if (!m_pullMode)
        return;

    qint64 bytesRead = readChunk(m_audioBuffer, m_periodSize);
    if (bytesRead > 0) {
        m_audioSink->write(m_audioBuffer, bytesRead);
        if (m_deviceState != QAudio::ActiveState) {
            m_deviceState = QAudio::ActiveState;
            emit stateChanged(m_deviceState);
        }
    }
}

void QZephyrAudioSource::reset()
{
    stop();
}

ZephyrInputPrivate::ZephyrInputPrivate(QZephyrAudioSource *audio)
    : m_audioDevice(audio)
{
}

ZephyrInputPrivate::~ZephyrInputPrivate() = default;

qint64 ZephyrInputPrivate::readData(char *data, qint64 len)
{
    return m_audioDevice->readChunk(data, len);
}

qint64 ZephyrInputPrivate::writeData(const char *, qint64)
{
    return 0;
}

QT_END_NAMESPACE

#include "moc_qzephyraudiosource_p.cpp"

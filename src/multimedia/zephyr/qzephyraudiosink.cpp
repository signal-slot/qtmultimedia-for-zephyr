// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qzephyraudiosink_p.h"
#include <QtMultimedia/private/qaudiohelpers_p.h>
#include <QLoggingCategory>

QT_BEGIN_NAMESPACE

Q_STATIC_LOGGING_CATEGORY(lcZephyrAudio, "qt.multimedia.zephyr.output");

// Weak-extern hooks resolved by Stage 2 (qt-zephyr-port module).
// Stage 1 leaves them unresolved (--unresolved-symbols=ignore-all),
// so calling the null address is guarded by pointer checks.
extern "C" __attribute__((weak))
int qzephyr_audio_open(int sample_rate, int channels, int bits_per_sample);
extern "C" __attribute__((weak))
void qzephyr_audio_close(void);
extern "C" __attribute__((weak))
int qzephyr_audio_write(const void *data, int size);
extern "C" __attribute__((weak))
int qzephyr_audio_bytes_free(void);

QZephyrAudioSink::QZephyrAudioSink(QAudioDevice device, const QAudioFormat &format,
                                   QObject *parent)
    : QPlatformAudioSink(std::move(device), format, parent)
{
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &QZephyrAudioSink::feedAudio);
}

QZephyrAudioSink::~QZephyrAudioSink()
{
    close();
}

QAudio::State QZephyrAudioSink::state() const
{
    return m_deviceState;
}

void QZephyrAudioSink::start(QIODevice *device)
{
    if (m_deviceState != QAudio::StoppedState)
        close();

    if (!m_pullMode && m_audioSource) {
        delete m_audioSource;
        m_audioSource = nullptr;
    }

    m_pullMode = true;
    m_audioSource = device;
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

QIODevice *QZephyrAudioSink::start()
{
    if (m_deviceState != QAudio::StoppedState)
        close();

    if (!m_pullMode && m_audioSource) {
        delete m_audioSource;
        m_audioSource = nullptr;
    }

    m_pullMode = false;
    m_audioSource = new ZephyrOutputPrivate(this);
    m_audioSource->open(QIODevice::WriteOnly | QIODevice::Unbuffered);
    m_errorState = QAudio::NoError;
    m_deviceState = QAudio::IdleState;

    if (!open()) {
        delete m_audioSource;
        m_audioSource = nullptr;
        m_errorState = QAudio::OpenError;
        m_deviceState = QAudio::StoppedState;
        emit stateChanged(m_deviceState);
        return nullptr;
    }

    emit stateChanged(m_deviceState);
    return m_audioSource;
}

void QZephyrAudioSink::stop()
{
    if (m_deviceState == QAudio::StoppedState)
        return;
    m_errorState = QAudio::NoError;
    m_deviceState = QAudio::StoppedState;
    close();
    emit stateChanged(m_deviceState);
}

bool QZephyrAudioSink::open()
{
    if (m_opened)
        return true;

    if (!qzephyr_audio_open) {
        qCWarning(lcZephyrAudio) << "qzephyr_audio_open not linked (Stage 2 missing)";
        return false;
    }

    m_needsFloatToInt16 = (m_format.sampleFormat() == QAudioFormat::Float);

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
        qCWarning(lcZephyrAudio) << "Unsupported sample format" << m_format.sampleFormat();
        return false;
    }

    int err = qzephyr_audio_open(m_format.sampleRate(), m_format.channelCount(), bitsPerSample);
    if (err < 0) {
        qCWarning(lcZephyrAudio) << "qzephyr_audio_open failed:" << err;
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

    qCDebug(lcZephyrAudio) << "Opened: rate=" << m_format.sampleRate()
                           << "ch=" << m_format.channelCount()
                           << "bits=" << bitsPerSample
                           << "periodSize=" << m_periodSize;
    return true;
}

void QZephyrAudioSink::close()
{
    m_timer->stop();

    if (m_opened) {
        if (qzephyr_audio_close)
            qzephyr_audio_close();
        delete[] m_audioBuffer;
        m_audioBuffer = nullptr;
        m_opened = false;
    }

    if (!m_pullMode && m_audioSource) {
        delete m_audioSource;
        m_audioSource = nullptr;
    }
}

qsizetype QZephyrAudioSink::bytesFree() const
{
    if (m_deviceState != QAudio::ActiveState && m_deviceState != QAudio::IdleState)
        return 0;

    qsizetype free;
    if (qzephyr_audio_bytes_free)
        free = qzephyr_audio_bytes_free();
    else
        free = m_periodSize;

    if (m_needsFloatToInt16)
        free = free * 2;
    return free;
}

qint64 QZephyrAudioSink::writeChunk(const char *data, qint64 len)
{
    if (!m_opened || !qzephyr_audio_write)
        return 0;

    qint64 toWrite = qMin(len, (qint64)bytesFree());
    if (toWrite <= 0)
        return 0;

    const char *src = data;
    QVarLengthArray<char, 4096> volumeAdjusted;
    if (volume() < 1.0f) {
        volumeAdjusted.resize(toWrite);
        QAudioHelperInternal::qMultiplySamples(volume(), m_format, data,
                                               volumeAdjusted.data(), toWrite);
        src = volumeAdjusted.constData();
    }

    int written;
    if (m_needsFloatToInt16) {
        int floatSamples = toWrite / sizeof(float);
        QVarLengthArray<qint16, 2048> int16Buf(floatSamples);
        const float *floatSrc = reinterpret_cast<const float *>(src);
        for (int i = 0; i < floatSamples; ++i) {
            float clamped = qBound(-1.0f, floatSrc[i], 1.0f);
            int16Buf[i] = static_cast<qint16>(clamped * 32767.0f);
        }
        int i2sBytes = floatSamples * sizeof(qint16);
        written = qzephyr_audio_write(int16Buf.constData(), i2sBytes);
        if (written > 0) {
            int floatBytes = (written / sizeof(qint16)) * sizeof(float);
            m_totalFrames += m_format.framesForBytes(floatBytes);
            if (m_deviceState != QAudio::ActiveState) {
                m_deviceState = QAudio::ActiveState;
                emit stateChanged(m_deviceState);
            }
            return floatBytes;
        }
    } else {
        written = qzephyr_audio_write(src, toWrite);
        if (written > 0) {
            m_totalFrames += m_format.framesForBytes(written);
            if (m_deviceState != QAudio::ActiveState) {
                m_deviceState = QAudio::ActiveState;
                emit stateChanged(m_deviceState);
            }
            return written;
        }
    }
    return 0;
}

void QZephyrAudioSink::setBufferSize(qsizetype value)
{
    if (m_deviceState == QAudio::StoppedState)
        m_bufferSize = value;
}

qsizetype QZephyrAudioSink::bufferSize() const
{
    return m_bufferSize;
}

qint64 QZephyrAudioSink::processedUSecs() const
{
    if (m_format.sampleRate() == 0)
        return 0;
    return qint64(1000000) * m_totalFrames / m_format.sampleRate();
}

void QZephyrAudioSink::resume()
{
    if (m_deviceState == QAudio::SuspendedState) {
        m_deviceState = m_suspendedInState;
        m_errorState = QAudio::NoError;
        m_suspended = false;
        m_timer->start(m_periodTimeUs / 1000);
        emit stateChanged(m_deviceState);
    }
}

void QZephyrAudioSink::suspend()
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

void QZephyrAudioSink::feedAudio()
{
    if (m_deviceState == QAudio::StoppedState || m_deviceState == QAudio::SuspendedState)
        return;

    if (!m_pullMode)
        return;

    int space = bytesFree();
    if (space <= 0)
        return;

    int toRead = qMin(space, (int)m_bufferSize);
    int bytesRead = m_audioSource->read(m_audioBuffer, toRead);

    if (bytesRead > 0) {
        writeChunk(m_audioBuffer, bytesRead);
    } else if (bytesRead == 0) {
        if (m_deviceState != QAudio::IdleState) {
            m_errorState = m_audioSource->atEnd() ? QAudio::NoError : QAudio::UnderrunError;
            setError(m_errorState);
            m_deviceState = QAudio::IdleState;
            emit stateChanged(m_deviceState);
        }
    } else {
        close();
        m_errorState = QAudio::IOError;
        setError(m_errorState);
        m_deviceState = QAudio::StoppedState;
        emit stateChanged(m_deviceState);
    }
}

void QZephyrAudioSink::reset()
{
    stop();
}

// ZephyrOutputPrivate — push-mode QIODevice

ZephyrOutputPrivate::ZephyrOutputPrivate(QZephyrAudioSink *audio)
    : m_audioDevice(audio)
{
}

ZephyrOutputPrivate::~ZephyrOutputPrivate() = default;

qint64 ZephyrOutputPrivate::readData(char *, qint64)
{
    return 0;
}

qint64 ZephyrOutputPrivate::writeData(const char *data, qint64 len)
{
    qint64 written = 0;
    int retry = 0;
    while (written < len && retry < 10) {
        if (m_audioDevice->m_deviceState != QAudio::ActiveState
            && m_audioDevice->m_deviceState != QAudio::IdleState)
            break;
        int chunk = m_audioDevice->writeChunk(data + written, len - written);
        if (chunk <= 0)
            retry++;
        else
            written += chunk;
    }
    return written;
}

QT_END_NAMESPACE

#include "moc_qzephyraudiosink_p.cpp"

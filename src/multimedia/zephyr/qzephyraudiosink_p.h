// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QZEPHYRAUDIOSINK_P_H
#define QZEPHYRAUDIOSINK_P_H

#include <QtCore/qtimer.h>
#include <QtCore/qiodevice.h>
#include <QtMultimedia/qaudio.h>
#include <QtMultimedia/qaudiodevice.h>
#include <private/qaudiosystem_p.h>

QT_BEGIN_NAMESPACE

class QZephyrAudioSink : public QPlatformAudioSink
{
    friend class ZephyrOutputPrivate;
    Q_OBJECT
public:
    QZephyrAudioSink(QAudioDevice device, const QAudioFormat &format, QObject *parent);
    ~QZephyrAudioSink();

    void start(QIODevice *device) override;
    QIODevice *start() override;
    void stop() override;
    void reset() override;
    void suspend() override;
    void resume() override;
    qsizetype bytesFree() const override;
    void setBufferSize(qsizetype value) override;
    qsizetype bufferSize() const override;
    qint64 processedUSecs() const override;
    QAudio::State state() const override;

private slots:
    void feedAudio();

private:
    bool open();
    void close();
    qint64 writeChunk(const char *data, qint64 len);

    QIODevice *m_audioSource = nullptr;
    QTimer *m_timer = nullptr;
    bool m_pullMode = true;
    bool m_opened = false;
    bool m_suspended = false;
    bool m_needsFloatToInt16 = false;

    QAudio::Error m_errorState = QAudio::NoError;
    QAudio::State m_deviceState = QAudio::StoppedState;
    QAudio::State m_suspendedInState = QAudio::SuspendedState;

    qsizetype m_bufferSize = 0;
    qsizetype m_periodSize = 0;
    qint64 m_totalFrames = 0;
    unsigned int m_periodTimeUs = 20000;

    char *m_audioBuffer = nullptr;
};

class ZephyrOutputPrivate : public QIODevice
{
    friend class QZephyrAudioSink;
    Q_OBJECT
public:
    ZephyrOutputPrivate(QZephyrAudioSink *audio);
    ~ZephyrOutputPrivate();

    qint64 readData(char *data, qint64 len) override;
    qint64 writeData(const char *data, qint64 len) override;

private:
    QZephyrAudioSink *m_audioDevice;
};

QT_END_NAMESPACE

#endif // QZEPHYRAUDIOSINK_P_H

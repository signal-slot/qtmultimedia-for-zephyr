// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QZEPHYRAUDIOSOURCE_P_H
#define QZEPHYRAUDIOSOURCE_P_H

#include <QtCore/qtimer.h>
#include <QtCore/qiodevice.h>
#include <QtMultimedia/qaudio.h>
#include <QtMultimedia/qaudiodevice.h>
#include <private/qaudiosystem_p.h>

QT_BEGIN_NAMESPACE

class QZephyrAudioSource : public QPlatformAudioSource
{
    friend class ZephyrInputPrivate;
    Q_OBJECT
public:
    QZephyrAudioSource(QAudioDevice device, const QAudioFormat &format, QObject *parent);
    ~QZephyrAudioSource();

    void start(QIODevice *device) override;
    QIODevice *start() override;
    void stop() override;
    void reset() override;
    void suspend() override;
    void resume() override;
    qsizetype bytesReady() const override;
    void setBufferSize(qsizetype value) override;
    qsizetype bufferSize() const override;
    qint64 processedUSecs() const override;
    QAudio::State state() const override;

private slots:
    void readAudio();

private:
    bool open();
    void close();
    qint64 readChunk(char *data, qint64 maxLen);

    QIODevice *m_audioSink = nullptr;
    QTimer *m_timer = nullptr;
    bool m_pullMode = true;
    bool m_opened = false;
    bool m_suspended = false;
    bool m_needsInt16ToFloat = false;

    QAudio::Error m_errorState = QAudio::NoError;
    QAudio::State m_deviceState = QAudio::StoppedState;
    QAudio::State m_suspendedInState = QAudio::SuspendedState;

    qsizetype m_bufferSize = 0;
    qsizetype m_periodSize = 0;
    qint64 m_totalFrames = 0;
    unsigned int m_periodTimeUs = 20000;

    char *m_audioBuffer = nullptr;
};

class ZephyrInputPrivate : public QIODevice
{
    friend class QZephyrAudioSource;
    Q_OBJECT
public:
    ZephyrInputPrivate(QZephyrAudioSource *audio);
    ~ZephyrInputPrivate();

    qint64 readData(char *data, qint64 len) override;
    qint64 writeData(const char *data, qint64 len) override;

private:
    QZephyrAudioSource *m_audioDevice;
};

QT_END_NAMESPACE

#endif // QZEPHYRAUDIOSOURCE_P_H

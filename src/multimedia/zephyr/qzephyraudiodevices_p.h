// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QZEPHYRAUDIODEVICES_P_H
#define QZEPHYRAUDIODEVICES_P_H

#include <QtMultimedia/private/qplatformaudiodevices_p.h>

QT_BEGIN_NAMESPACE

class QZephyrAudioDevices : public QPlatformAudioDevices
{
public:
    QZephyrAudioDevices();

    QList<QAudioDevice> findAudioInputs() const override;
    QList<QAudioDevice> findAudioOutputs() const override;

    QPlatformAudioSource *createAudioSource(const QAudioDevice &deviceInfo,
                                            const QAudioFormat &format,
                                            QObject *parent) override;
    QPlatformAudioSink *createAudioSink(const QAudioDevice &deviceInfo,
                                        const QAudioFormat &format,
                                        QObject *parent) override;

    QLatin1String backendName() const override { return QLatin1String("zephyr"); }
};

QT_END_NAMESPACE

#endif // QZEPHYRAUDIODEVICES_P_H

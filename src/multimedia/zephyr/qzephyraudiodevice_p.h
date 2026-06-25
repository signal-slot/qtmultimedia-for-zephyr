// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QZEPHYRAUDIODEVICE_P_H
#define QZEPHYRAUDIODEVICE_P_H

#include <QtMultimedia/qaudio.h>
#include <QtMultimedia/private/qaudiodevice_p.h>

QT_BEGIN_NAMESPACE

class QZephyrAudioDeviceInfo : public QAudioDevicePrivate
{
public:
    QZephyrAudioDeviceInfo(const QByteArray &dev, const QString &description,
                           QAudioDevice::Mode mode);
    ~QZephyrAudioDeviceInfo();
};

QT_END_NAMESPACE

#endif // QZEPHYRAUDIODEVICE_P_H

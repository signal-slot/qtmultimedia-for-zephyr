// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qzephyraudiodevice_p.h"

QT_BEGIN_NAMESPACE

static QAudioDevicePrivate::AudioDeviceFormat createZephyrAudioDeviceFormat(QAudioDevice::Mode mode)
{
    QAudioDevicePrivate::AudioDeviceFormat format;

    format.minimumChannelCount = 1;
    format.maximumChannelCount = 2;
    format.minimumSampleRate = 8000;
    format.maximumSampleRate = 48000;
    format.supportedSampleFormats = {
        QAudioFormat::Int16,
        QAudioFormat::Int32,
        QAudioFormat::Float,
    };
    format.preferredFormat.setChannelCount(mode == QAudioDevice::Input ? 1 : 2);
    format.preferredFormat.setSampleFormat(QAudioFormat::Int16);
    format.preferredFormat.setSampleRate(48000);

    return format;
}

QZephyrAudioDeviceInfo::QZephyrAudioDeviceInfo(const QByteArray &dev, const QString &desc,
                                               QAudioDevice::Mode mode)
    : QAudioDevicePrivate(dev, mode, desc, true, createZephyrAudioDeviceFormat(mode))
{
}

QZephyrAudioDeviceInfo::~QZephyrAudioDeviceInfo() = default;

QT_END_NAMESPACE

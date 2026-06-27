// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qzephyraudiodevices_p.h"
#include "qzephyraudiodevice_p.h"
#include "qzephyraudiosink_p.h"
#include "qzephyraudiosource_p.h"

QT_BEGIN_NAMESPACE

QZephyrAudioDevices::QZephyrAudioDevices()
    : QPlatformAudioDevices()
{
}

QList<QAudioDevice> QZephyrAudioDevices::findAudioInputs() const
{
    QList<QAudioDevice> devices;
    auto info = std::make_unique<QZephyrAudioDeviceInfo>(
            "zephyr_i2s_in", QStringLiteral("Zephyr I2S Audio Input"), QAudioDevice::Input);
    devices.append(QAudioDevicePrivate::createQAudioDevice(std::move(info)));
    return devices;
}

QList<QAudioDevice> QZephyrAudioDevices::findAudioOutputs() const
{
    QList<QAudioDevice> devices;
    auto info = std::make_unique<QZephyrAudioDeviceInfo>(
            "zephyr_i2s", QStringLiteral("Zephyr I2S Audio Output"), QAudioDevice::Output);
    devices.append(QAudioDevicePrivate::createQAudioDevice(std::move(info)));
    return devices;
}

QPlatformAudioSource *QZephyrAudioDevices::createAudioSource(const QAudioDevice &deviceInfo,
                                                             const QAudioFormat &format,
                                                             QObject *parent)
{
    return new QZephyrAudioSource(deviceInfo, format, parent);
}

QPlatformAudioSink *QZephyrAudioDevices::createAudioSink(const QAudioDevice &deviceInfo,
                                                         const QAudioFormat &format,
                                                         QObject *parent)
{
    return new QZephyrAudioSink(deviceInfo, format, parent);
}

QT_END_NAMESPACE

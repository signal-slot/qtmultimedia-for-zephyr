// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qautoresetevent_zephyr_p.h"

QT_BEGIN_NAMESPACE

namespace QtPrivate {

QAutoResetEventZephyr::QAutoResetEventZephyr(QObject *parent)
    : QObject(parent)
{
}

QAutoResetEventZephyr::~QAutoResetEventZephyr() = default;

void QAutoResetEventZephyr::set()
{
    bool wasPending = m_pending.test_and_set();
    if (wasPending)
        return;

    QMetaObject::invokeMethod(this, [this] {
        m_pending.clear();
        emit activated();
    }, Qt::QueuedConnection);
}

} // namespace QtPrivate

QT_END_NAMESPACE

#include "moc_qautoresetevent_zephyr_p.cpp"

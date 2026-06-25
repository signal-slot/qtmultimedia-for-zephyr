// Copyright (C) 2024 Signal Slot Inc.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QAUTORESETEVENT_ZEPHYR_P_H
#define QAUTORESETEVENT_ZEPHYR_P_H

#include <QtCore/qobject.h>
#include <QtCore/qtimer.h>
#include <QtMultimedia/qtmultimediaexports.h>
#include <atomic>

QT_BEGIN_NAMESPACE

namespace QtPrivate {

class Q_MULTIMEDIA_EXPORT QAutoResetEventZephyr final : public QObject
{
    Q_OBJECT

public:
    explicit QAutoResetEventZephyr(QObject *parent = nullptr);
    ~QAutoResetEventZephyr();
    Q_DISABLE_COPY_MOVE(QAutoResetEventZephyr)

    bool isValid() const { return true; }

    void set();

    template <typename... Args>
    QMetaObject::Connection callOnActivated(Args &&...args)
    {
        return connect(this, &QAutoResetEventZephyr::activated, std::forward<Args>(args)...);
    }

    template <typename Functor>
    QMetaObject::Connection callOnActivated(Functor &&functor)
    {
        return connect(this, &QAutoResetEventZephyr::activated, this,
                       std::forward<Functor>(functor));
    }

Q_SIGNALS:
    void activated();

private:
    std::atomic_flag m_pending{};
};

} // namespace QtPrivate

QT_END_NAMESPACE

#endif // QAUTORESETEVENT_ZEPHYR_P_H

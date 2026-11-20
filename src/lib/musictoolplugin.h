/*
 * Copyright (C) 2026 Chupligin Sergey <neochapay@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifndef MUSICTOOLPLUGIN_H
#define MUSICTOOLPLUGIN_H

#include "glaciermusic_global.h"

#include <QObject>

class GLACIERMUSIC_EXPORT MusicToolPlugin : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)

public:
    virtual ~MusicToolPlugin() { }

    virtual bool enabled() = 0;
    virtual QString id() = 0;
    virtual QString name() = 0;
    virtual QString description() = 0;

    Q_INVOKABLE virtual void run() = 0;

signals:
    void progressChanged(float progress);
    void finished();
    void errorOccurred(const QString& error);
};

Q_DECLARE_INTERFACE(MusicToolPlugin, "GlacierMusic.ToolPlugin")

#endif // MUSICTOOLPLUGIN_H

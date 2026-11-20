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

#ifndef LOUDNESSNORMALIZERPLUGIN_H
#define LOUDNESSNORMALIZERPLUGIN_H

#include <musictoolplugin.h>

class QThread;
class NormalizationWorker;

class LoudnessNormalizerPlugin : public MusicToolPlugin {
    Q_OBJECT
    Q_INTERFACES(MusicToolPlugin)
    Q_PLUGIN_METADATA(IID "GlacierMusic.ToolPlugin")

public:
    explicit LoudnessNormalizerPlugin(QObject* parent = nullptr);
    ~LoudnessNormalizerPlugin();

    bool enabled() override;
    QString id() override;
    QString name() override;
    QString description() override;

    Q_INVOKABLE void run() override;

private slots:
    void onWorkerFinished();

private:
    QThread* m_thread = nullptr;
    NormalizationWorker* m_worker = nullptr;
    bool m_running = false;
};

#endif // LOUDNESSNORMALIZERPLUGIN_H

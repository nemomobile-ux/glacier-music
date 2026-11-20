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

#include "loudnessnormalizerplugin.h"
#include "normalizationworker.h"

#include <QThread>

LoudnessNormalizerPlugin::LoudnessNormalizerPlugin(QObject* parent)
    : MusicToolPlugin()
{
    Q_UNUSED(parent)
}

LoudnessNormalizerPlugin::~LoudnessNormalizerPlugin()
{
    if (m_thread) {
        m_thread->quit();
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
    delete m_worker;
    m_worker = nullptr;
}

bool LoudnessNormalizerPlugin::enabled()
{
    return true;
}

QString LoudnessNormalizerPlugin::id()
{
    return QStringLiteral("loudnessnormalizer");
}

QString LoudnessNormalizerPlugin::name()
{
    return tr("Loudness normalization");
}

QString LoudnessNormalizerPlugin::description()
{
    return tr("Analyze all tracks in the collection and normalize playback volume");
}

void LoudnessNormalizerPlugin::run()
{
    if (m_running) {
        return;
    }

    m_running = true;
    m_thread = new QThread(this);
    m_worker = new NormalizationWorker();
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &NormalizationWorker::normalizeCollection);
    connect(m_worker, &NormalizationWorker::progressChanged, this, &MusicToolPlugin::progressChanged);
    connect(m_worker, &NormalizationWorker::errorOccurred, this, &MusicToolPlugin::errorOccurred);
    connect(m_worker, &NormalizationWorker::finished, this, &LoudnessNormalizerPlugin::onWorkerFinished);
    connect(m_worker, &NormalizationWorker::finished, m_thread, &QThread::quit);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);

    m_thread->start();
}

void LoudnessNormalizerPlugin::onWorkerFinished()
{
    m_running = false;
    m_worker = nullptr;
    m_thread = nullptr;
    emit finished();
}

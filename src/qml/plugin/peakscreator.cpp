/*
 * Copyright (C) 2021-2024 Chupligin Sergey <neochapay@gmail.com>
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

#include "peakscreator.h"

#include <QAudioFormat>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <QtMath>

#include <algorithm>

namespace {
constexpr int kTargetPeakCount = 120;
}

PeaksCreator::PeaksCreator(QObject* parent)
    : QObject(parent)
    , m_decoder(new QAudioDecoder(this))
{
    connect(m_decoder, &QAudioDecoder::bufferReady, this, &PeaksCreator::onBufferReady);
    connect(m_decoder, &QAudioDecoder::finished, this, &PeaksCreator::onFinished);
    connect(m_decoder, QOverload<QAudioDecoder::Error>::of(&QAudioDecoder::error),
        this, &PeaksCreator::onError);

    m_peaksDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/peaks");
    QDir peaks(m_peaksDir);
    if (!peaks.exists()) {
        peaks.mkpath(m_peaksDir);
    }
}

void PeaksCreator::setFileName(const QString& path)
{
    if (path.isEmpty() || path == m_fileName) {
        return;
    }

    QString localPath = path;
    if (localPath.startsWith(QStringLiteral("file://"))) {
        localPath = QUrl(path).toLocalFile();
    }

    if (!QFile::exists(localPath)) {
        return;
    }

    m_fileName = localPath;

    const QString hashFileName = QString::fromLatin1(
        QCryptographicHash::hash(m_fileName.toUtf8(), QCryptographicHash::Md5).toHex());
    m_peaksFile = m_peaksDir + QLatin1Char('/') + hashFileName + QStringLiteral(".v2.peak");
}

void PeaksCreator::getPeaks()
{
    m_samples.clear();
    m_bufferPeaks.clear();

    if (m_fileName.isEmpty() || m_peaksFile.isEmpty()) {
        emit peaksReady(m_samples);
        return;
    }

    QFile peaksFile(m_peaksFile);
    if (peaksFile.exists()) {
        loadPeaksFromFile();
    } else {
        loadAudioFile();
    }
}

void PeaksCreator::loadAudioFile()
{
    if (m_fileName.isEmpty()) {
        emit peaksReady(m_samples);
        return;
    }

    m_bufferPeaks.clear();
    m_decoder->setSource(QUrl::fromLocalFile(m_fileName));
    m_decoder->start();
}

double PeaksCreator::bufferLevel(const QAudioBuffer& buffer) const
{
    if (!buffer.isValid() || buffer.frameCount() <= 0) {
        return 0.0;
    }

    const QAudioFormat format = buffer.format();
    const int frames = buffer.frameCount();
    const int channels = qMax(1, format.channelCount());
    const int samples = frames * channels;
    if (samples <= 0) {
        return 0.0;
    }

    double sumSquares = 0.0;

    switch (format.sampleFormat()) {
    case QAudioFormat::Float: {
        const float* data = buffer.constData<float>();
        for (int i = 0; i < samples; ++i) {
            const double v = static_cast<double>(data[i]);
            sumSquares += v * v;
        }
        break;
    }
    case QAudioFormat::Int16: {
        const qint16* data = buffer.constData<qint16>();
        for (int i = 0; i < samples; ++i) {
            const double v = static_cast<double>(data[i]) / 32768.0;
            sumSquares += v * v;
        }
        break;
    }
    case QAudioFormat::Int32: {
        const qint32* data = buffer.constData<qint32>();
        constexpr double maxValue = 2147483648.0;
        for (int i = 0; i < samples; ++i) {
            const double v = static_cast<double>(data[i]) / maxValue;
            sumSquares += v * v;
        }
        break;
    }
    case QAudioFormat::UInt8: {
        const quint8* data = buffer.constData<quint8>();
        for (int i = 0; i < samples; ++i) {
            const double v = (static_cast<double>(data[i]) - 128.0) / 128.0;
            sumSquares += v * v;
        }
        break;
    }
    default:
        return 0.0;
    }

    const double rms = qSqrt(sumSquares / static_cast<double>(samples));
    return qBound(0.0, rms, 1.0);
}

void PeaksCreator::onBufferReady()
{
    const QAudioBuffer buffer = m_decoder->read();
    if (!buffer.isValid()) {
        return;
    }
    m_bufferPeaks.append(bufferLevel(buffer));
}

void PeaksCreator::onFinished()
{
    m_samples.clear();

    if (m_bufferPeaks.isEmpty()) {
        m_bufferPeaks.clear();
        emit peaksReady(m_samples);
        return;
    }

    const int sourceCount = m_bufferPeaks.size();
    const int targetCount = qMin(kTargetPeakCount, sourceCount);
    m_samples.reserve(targetCount);

    for (int i = 0; i < targetCount; ++i) {
        const int start = (i * sourceCount) / targetCount;
        const int end = ((i + 1) * sourceCount) / targetCount;
        double maxPeak = 0.0;
        for (int j = start; j < end && j < sourceCount; ++j) {
            maxPeak = qMax(maxPeak, m_bufferPeaks.at(j));
        }
        m_samples.append(maxPeak);
    }

    m_bufferPeaks.clear();
    savePeaksToFile();
    emit peaksReady(m_samples);
}

void PeaksCreator::onError()
{
    qWarning() << "PeaksCreator decode error for" << m_fileName;
    m_bufferPeaks.clear();
    m_samples.clear();
    emit peaksReady(m_samples);
}

void PeaksCreator::loadPeaksFromFile()
{
    m_samples.clear();
    QFile peakFile(m_peaksFile);
    if (!peakFile.exists() || !peakFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        loadAudioFile();
        return;
    }

    const QString data = QString::fromUtf8(peakFile.readLine());
    peakFile.close();

    const QStringList fields = data.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& value : fields) {
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        if (ok) {
            m_samples.append(parsed);
        }
    }

    if (m_samples.isEmpty()) {
        QFile::remove(m_peaksFile);
        loadAudioFile();
        return;
    }

    emit peaksReady(m_samples);
}

void PeaksCreator::savePeaksToFile()
{
    if (m_samples.isEmpty() || m_peaksFile.isEmpty()) {
        return;
    }

    QDir().mkpath(m_peaksDir);
    QFile file(m_peaksFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        return;
    }

    QTextStream out(&file);
    for (const double value : m_samples) {
        out << value << ';';
    }
    file.close();
}

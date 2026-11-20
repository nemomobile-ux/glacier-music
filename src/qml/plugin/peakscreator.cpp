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

#include <QDir>
#include <QStandardPaths>

// NEED TO FIX
static const int INTERVAL = 60;

PeaksCreator::PeaksCreator(QObject* parent)
    : QObject(parent)
    , m_decoder(new QAudioDecoder(this))
{
    connect(m_decoder, &QAudioDecoder::bufferReady,
        this, &PeaksCreator::mSetBuffer);

    connect(m_decoder, &QAudioDecoder::finished,
        this, &PeaksCreator::mSavePeaksToFile);

    m_peaksDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/peaks";
    QDir peaks(m_peaksDir);
    if (!peaks.exists()) {
        peaks.mkpath(m_peaksDir);
    }
}

void PeaksCreator::setFileName(QString path)
{
    if (path == m_fileName) {
        return;
    }

    QFile audioFile(path);
    if (!audioFile.exists()) {
        return;
    }
    m_fileName = path;

    /*Check if we have saved peaks of this file*/
    QString hashFileName = QString("%1").arg(QString(QCryptographicHash::hash(m_fileName.toUtf8(), QCryptographicHash::Md5).toHex()));
    m_peaksFile = m_peaksDir + "/" + hashFileName + ".peak";
}

void PeaksCreator::getPeaks()
{
    m_samples.clear();
    QFile peaksFile(m_peaksFile);
    if (peaksFile.exists()) {
        mLoadPeaksFromFile();
    } else {
        loadAudioFile();
    }
}

void PeaksCreator::loadAudioFile()
{
    if (m_fileName.isEmpty()) {
        qDebug() << "Wrong filename";
        return;
    }

    m_audioData.clear();
    m_duration = 0;

    QAudioFormat desiredFormat;
    desiredFormat.setChannelCount(2);
//    desiredFormat.setCodec("audio/x-raw");
    desiredFormat.setSampleFormat(QAudioFormat::UInt8);
    desiredFormat.setSampleRate(48000);
//    desiredFormat.setSampleSize(64);

    m_decoder->setSource(m_fileName);
    m_decoder->setAudioFormat(desiredFormat);
    m_decoder->start();
}

void PeaksCreator::mSetBuffer()
{
    m_buffer = m_decoder->read();
    if (!m_buffer.isValid()) {
        return;
    }
    m_audioData.append(m_buffer.constData<char>(), m_buffer.byteCount());
    m_duration += m_buffer.duration();
}

void PeaksCreator::mLoadPeaksFromFile()
{
    m_samples.clear();
    QFile peakFile(m_peaksFile);
    if (!peakFile.exists() || !peakFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        loadAudioFile();
        return;
    }

    const QString data = QString::fromUtf8(peakFile.readLine());
    peakFile.close();

    const QStringList fields = data.split(';', Qt::SkipEmptyParts);
    for (const QString& value : fields) {
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        if (ok) {
            m_samples.append(parsed);
        }
    }
    emit peaksReady(m_samples);
}

void PeaksCreator::mSavePeaksToFile()
{
    m_samples.clear();

    if (m_audioData.isEmpty() || m_duration <= 0) {
        m_audioData.clear();
        m_audioData.squeeze();
        m_duration = 0;
        emit peaksReady(m_samples);
        return;
    }

    QFile file(m_peaksFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_audioData.clear();
        m_audioData.squeeze();
        m_duration = 0;
        emit peaksReady(m_samples);
        return;
    }
    QTextStream out(&file);

    qint64 durationUnits = m_duration / (1000 * 60);
    durationUnits -= durationUnits % INTERVAL;

    if (durationUnits <= 0) {
        file.close();
        m_audioData.clear();
        m_audioData.squeeze();
        m_duration = 0;
        emit peaksReady(m_samples);
        return;
    }

    const double bytesPerUnit = static_cast<double>(m_audioData.size()) / static_cast<double>(durationUnits);
    const short* buf = reinterpret_cast<const short*>(m_audioData.constData());
    const qint64 sampleCount = m_audioData.size() / static_cast<qint64>(sizeof(short));

    for (qint64 i = 0; i < durationUnits; i += INTERVAL) {
        double sum = 0;
        double iteratorCount = 0;
        qint64 j = static_cast<qint64>(bytesPerUnit * i) / 2;
        const qint64 k = static_cast<qint64>(j + (bytesPerUnit * INTERVAL) / 2);

        for (; j < k; j += 2) {
            if (j < 0 || j >= sampleCount) {
                break;
            }
            sum += qFabs(static_cast<double>(buf[j]));
            iteratorCount++;
        }

        if (iteratorCount > 0) {
            const double outData = sum / iteratorCount;
            out << outData << ";";
            m_samples.append(outData);
        }
    }

    file.close();
    m_audioData.clear();
    m_audioData.squeeze();
    m_duration = 0;
    emit peaksReady(m_samples);
}

qreal PeaksCreator::mGetPeakValue(const QAudioFormat& format)
{
    qreal ret(0);
    if (format.isValid()) {
        switch (format.sampleFormat()) {
        case QAudioFormat::Unknown:
            break;
        case QAudioFormat::Float:
            if (format.bytesPerSample() != 32) // other sample formats are not supported
                ret = 0;
            else
                ret = 1.00003;
            break;
        case QAudioFormat::Int32:
        case QAudioFormat::Int16:
                ret = SHRT_MAX;
            break;
        case QAudioFormat::UInt8:
                ret = UCHAR_MAX;
            break;
        default:
            break;
        }
    }
    return ret;
}

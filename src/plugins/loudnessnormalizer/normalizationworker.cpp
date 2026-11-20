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

#include "normalizationworker.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QDebug>
#include <QEventLoop>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>

#include <QtMath>

namespace {
constexpr double kTargetPeak = 0.9;

QSqlDatabase normalizationDatabase()
{
    const QString connectionName = QStringLiteral("loudness-normalizer-%1")
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);

    QSqlDatabase db;
    if (QSqlDatabase::contains(connectionName)) {
        db = QSqlDatabase::database(connectionName);
    } else {
        db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        db.setDatabaseName(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/db.sql"));
    }

    if (!db.isOpen()) {
        db.open();
    }

    return db;
}
}

NormalizationWorker::NormalizationWorker(QObject* parent)
    : QObject(parent)
{
}

double NormalizationWorker::analyzePeak(const QString& fileName)
{
    if (fileName.isEmpty() || !QFile::exists(fileName)) {
        return 1.0;
    }

    QAudioDecoder decoder;
    decoder.setSource(QUrl::fromLocalFile(fileName));

    QAudioFormat desiredFormat;
    desiredFormat.setSampleFormat(QAudioFormat::Float);
    desiredFormat.setChannelCount(2);
    desiredFormat.setSampleRate(48000);
    decoder.setAudioFormat(desiredFormat);

    QEventLoop loop;
    double peak = 0.0;
    bool hadError = false;

    QObject::connect(&decoder, &QAudioDecoder::bufferReady, &loop, [&decoder, &peak]() {
        const QAudioBuffer buffer = decoder.read();
        if (!buffer.isValid() || buffer.frameCount() <= 0) {
            return;
        }

        const QAudioFormat format = buffer.format();
        const int frames = buffer.frameCount();
        const int channels = format.channelCount();

        switch (format.sampleFormat()) {
        case QAudioFormat::Float: {
            const float* data = buffer.constData<float>();
            const int samples = frames * channels;
            for (int i = 0; i < samples; ++i) {
                peak = qMax(peak, static_cast<double>(qAbs(data[i])));
            }
            break;
        }
        case QAudioFormat::Int16: {
            const qint16* data = buffer.constData<qint16>();
            const int samples = frames * channels;
            for (int i = 0; i < samples; ++i) {
                peak = qMax(peak, qAbs(static_cast<double>(data[i])) / 32768.0);
            }
            break;
        }
        case QAudioFormat::Int32: {
            const qint32* data = buffer.constData<qint32>();
            const int samples = frames * channels;
            constexpr double maxValue = 2147483648.0;
            for (int i = 0; i < samples; ++i) {
                peak = qMax(peak, qAbs(static_cast<double>(data[i])) / maxValue);
            }
            break;
        }
        case QAudioFormat::UInt8: {
            const quint8* data = buffer.constData<quint8>();
            const int samples = frames * channels;
            for (int i = 0; i < samples; ++i) {
                peak = qMax(peak, qAbs(static_cast<double>(data[i]) - 128.0) / 128.0);
            }
            break;
        }
        default:
            break;
        }
    });

    QObject::connect(&decoder, QOverload<QAudioDecoder::Error>::of(&QAudioDecoder::error), &loop,
        [&loop, &hadError, &fileName](QAudioDecoder::Error) {
            hadError = true;
            qWarning() << "Normalization decode error for" << fileName;
            loop.quit();
        });

    QObject::connect(&decoder, &QAudioDecoder::finished, &loop, &QEventLoop::quit);

    decoder.start();
    loop.exec();

    if (hadError || peak <= 0.00001) {
        return 1.0;
    }

    double gain = kTargetPeak / peak;
    gain = qBound(0.1, gain, 5.0);
    return gain;
}

void NormalizationWorker::normalizeCollection()
{
    QSqlDatabase db = normalizationDatabase();
    if (!db.isValid() || !db.isOpen()) {
        emit errorOccurred(QStringLiteral("Cannot open music database"));
        emit finished();
        return;
    }

    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT id, filename FROM tracks"))) {
        emit errorOccurred(query.lastError().text());
        emit finished();
        return;
    }

    QList<QPair<int, QString>> tracks;
    while (query.next()) {
        tracks.append(qMakePair(query.value(0).toInt(), query.value(1).toString()));
    }

    if (tracks.isEmpty()) {
        emit progressChanged(1.0f);
        emit finished();
        return;
    }

    const int total = tracks.size();
    for (int i = 0; i < total; ++i) {
        const int id = tracks.at(i).first;
        const QString fileName = tracks.at(i).second;
        const double gain = analyzePeak(fileName);

        QSqlQuery updateQuery(db);
        updateQuery.prepare(QStringLiteral("UPDATE tracks SET gain = :gain WHERE id = :id"));
        updateQuery.bindValue(QStringLiteral(":gain"), gain);
        updateQuery.bindValue(QStringLiteral(":id"), id);
        if (!updateQuery.exec()) {
            qWarning() << "Failed to update gain for track" << id << updateQuery.lastError().text();
        }

        emit progressChanged(static_cast<float>(i + 1) / static_cast<float>(total));
    }

    emit finished();
}

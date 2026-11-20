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

#ifndef ACOUSTIDWORKER_H
#define ACOUSTIDWORKER_H

#include <QObject>
#include <QSqlDatabase>
#include <QVariantMap>

class AcoustIdWorker : public QObject {
    Q_OBJECT
public:
    explicit AcoustIdWorker(QObject* parent = nullptr);

public slots:
    void processCollection();

signals:
    void progressChanged(float progress);
    void finished();
    void errorOccurred(const QString& error);

private:
    struct TrackInfo {
        int id = 0;
        int artistId = 0;
        QString fileName;
        QString title;
        QString album;
        QString artist;
        QString genre;
        int track = 0;
        int year = 0;
    };

    struct FingerprintResult {
        bool ok = false;
        int duration = 0;
        QString fingerprint;
    };

    struct MetadataResult {
        bool ok = false;
        double score = 0.0;
        QString title;
        QString artist;
        QString album;
        QString genre;
        int track = 0;
        int year = 0;
    };

    QSqlDatabase database() const;
    FingerprintResult fingerprint(const QString& fileName) const;
    MetadataResult lookup(const QString& apiKey, const FingerprintResult& fp) const;
    bool ensureArtist(QSqlDatabase& db, const QString& artistName, int& artistId) const;
    bool applyResult(QSqlDatabase& db, const TrackInfo& track, const MetadataResult& meta, bool fillOnlyEmpty);
    bool writeFileTags(const TrackInfo& original, const MetadataResult& meta, bool fillOnlyEmpty) const;
};

#endif // ACOUSTIDWORKER_H

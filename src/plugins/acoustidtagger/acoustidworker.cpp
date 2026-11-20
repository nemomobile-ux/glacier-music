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

#include "acoustidworker.h"

#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>

#include <QDebug>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <QUrlQuery>

AcoustIdWorker::AcoustIdWorker(QObject* parent)
    : QObject(parent)
{
}

QSqlDatabase AcoustIdWorker::database() const
{
    const QString connectionName = QStringLiteral("acoustid-tagger-%1")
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

AcoustIdWorker::FingerprintResult AcoustIdWorker::fingerprint(const QString& fileName) const
{
    FingerprintResult result;
    if (fileName.isEmpty() || !QFile::exists(fileName)) {
        return result;
    }

    QProcess proc;
    proc.start(QStringLiteral("fpcalc"), { QStringLiteral("-json"), fileName });
    if (!proc.waitForFinished(120000)) {
        proc.kill();
        proc.waitForFinished(2000);
        qWarning() << "fpcalc timeout for" << fileName;
        return result;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        qWarning() << "fpcalc failed for" << fileName << proc.readAllStandardError();
        return result;
    }

    const QByteArray out = proc.readAllStandardOutput();
    const QJsonDocument doc = QJsonDocument::fromJson(out);
    if (!doc.isObject()) {
        return result;
    }
    const QJsonObject obj = doc.object();
    result.duration = static_cast<int>(obj.value(QStringLiteral("duration")).toDouble());
    result.fingerprint = obj.value(QStringLiteral("fingerprint")).toString();
    result.ok = result.duration > 0 && !result.fingerprint.isEmpty();
    return result;
}

AcoustIdWorker::MetadataResult AcoustIdWorker::lookup(const QString& apiKey, const FingerprintResult& fp) const
{
    MetadataResult meta;
    if (!fp.ok || apiKey.isEmpty()) {
        return meta;
    }

    QUrl url(QStringLiteral("https://api.acoustid.org/v2/lookup"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client"), apiKey);
    query.addQueryItem(QStringLiteral("duration"), QString::number(fp.duration));
    query.addQueryItem(QStringLiteral("fingerprint"), fp.fingerprint);
    query.addQueryItem(QStringLiteral("meta"), QStringLiteral("recordings releases releasegroups"));
    url.setQuery(query);

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("GlacierMusic/1.0 ( https://github.com/nemomobile-ux/glacier-music )"));

    QEventLoop loop;
    QNetworkReply* reply = nam.get(req);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (!reply) {
        return meta;
    }

    const QByteArray data = reply->readAll();
    const QNetworkReply::NetworkError err = reply->error();
    reply->deleteLater();
    if (err != QNetworkReply::NoError) {
        qWarning() << "AcoustID lookup error:" << err;
        return meta;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        return meta;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("status")).toString() != QStringLiteral("ok")) {
        qWarning() << "AcoustID status:" << root.value(QStringLiteral("status")).toString() << root.value(QStringLiteral("error")).toObject();
        return meta;
    }

    const QJsonArray results = root.value(QStringLiteral("results")).toArray();
    double bestScore = 0.0;
    QJsonObject bestRecording;

    for (const QJsonValue& rv : results) {
        const QJsonObject r = rv.toObject();
        const double score = r.value(QStringLiteral("score")).toDouble();
        const QJsonArray recordings = r.value(QStringLiteral("recordings")).toArray();
        for (const QJsonValue& recV : recordings) {
            const QJsonObject rec = recV.toObject();
            if (score > bestScore && !rec.value(QStringLiteral("title")).toString().isEmpty()) {
                bestScore = score;
                bestRecording = rec;
            }
        }
    }

    if (bestRecording.isEmpty() || bestScore < 0.5) {
        return meta;
    }

    meta.ok = true;
    meta.score = bestScore;
    meta.title = bestRecording.value(QStringLiteral("title")).toString();

    QStringList artists;
    for (const QJsonValue& av : bestRecording.value(QStringLiteral("artists")).toArray()) {
        const QString name = av.toObject().value(QStringLiteral("name")).toString();
        if (!name.isEmpty()) {
            artists << name;
        }
    }
    if (!artists.isEmpty()) {
        meta.artist = artists.join(QStringLiteral(", "));
    }

    const QJsonArray releases = bestRecording.value(QStringLiteral("releases")).toArray();
    if (!releases.isEmpty()) {
        const QJsonObject rel = releases.first().toObject();
        meta.album = rel.value(QStringLiteral("title")).toString();
        const QString date = rel.value(QStringLiteral("date")).toObject().value(QStringLiteral("year")).toVariant().toString();
        // date can be object with year or string "YYYY..." depending on API; try both
        if (!date.isEmpty()) {
            meta.year = date.left(4).toInt();
        } else {
            const QJsonValue dv = rel.value(QStringLiteral("date"));
            if (dv.isString()) {
                meta.year = dv.toString().left(4).toInt();
            } else if (dv.isObject()) {
                meta.year = dv.toObject().value(QStringLiteral("year")).toInt();
            }
        }

        const QJsonArray mediums = rel.value(QStringLiteral("mediums")).toArray();
        if (!mediums.isEmpty()) {
            const QJsonArray tracks = mediums.first().toObject().value(QStringLiteral("tracks")).toArray();
            if (!tracks.isEmpty()) {
                // try to find matching track title
                for (const QJsonValue& tv : tracks) {
                    const QJsonObject to = tv.toObject();
                    if (to.value(QStringLiteral("title")).toString() == meta.title) {
                        meta.track = to.value(QStringLiteral("position")).toInt();
                        break;
                    }
                }
                if (meta.track == 0) {
                    meta.track = tracks.first().toObject().value(QStringLiteral("position")).toInt();
                }
            }
        }
    }

    const QJsonArray rgs = bestRecording.value(QStringLiteral("releasegroups")).toArray();
    if (meta.album.isEmpty() && !rgs.isEmpty()) {
        meta.album = rgs.first().toObject().value(QStringLiteral("title")).toString();
    }

    return meta;
}

bool AcoustIdWorker::ensureArtist(QSqlDatabase& db, const QString& artistName, int& artistId) const
{
    if (artistName.isEmpty()) {
        artistId = 0;
        return true;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT id FROM artist WHERE name = :name"));
    q.bindValue(QStringLiteral(":name"), artistName);
    if (q.exec() && q.next()) {
        artistId = q.value(0).toInt();
        return true;
    }
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO artist(name) VALUES(:name)"));
    q.bindValue(QStringLiteral(":name"), artistName);
    if (!q.exec()) {
        return false;
    }
    q.prepare(QStringLiteral("SELECT id FROM artist WHERE name = :name"));
    q.bindValue(QStringLiteral(":name"), artistName);
    if (q.exec() && q.next()) {
        artistId = q.value(0).toInt();
        return true;
    }
    return false;
}

bool AcoustIdWorker::writeFileTags(const TrackInfo& original, const MetadataResult& meta, bool fillOnlyEmpty) const
{
    TagLib::FileRef ref(original.fileName.toUtf8().constData());
    if (ref.isNull() || !ref.tag()) {
        return false;
    }

    auto chooseStr = [&](const QString& cur, const QString& found) {
        if (found.isEmpty()) return cur;
        if (fillOnlyEmpty && !cur.isEmpty() && cur != QStringLiteral("Unknown Artist") && cur != QStringLiteral("Unknown Track")) return cur;
        // if current looks like filename-derived title, allow replace? keep simple
        return found;
    };
    auto chooseInt = [&](int cur, int found) {
        if (found <= 0) return cur;
        if (fillOnlyEmpty && cur > 0) return cur;
        return found;
    };

    const QString newTitle = chooseStr(original.title, meta.title);
    const QString newArtist = chooseStr(original.artist, meta.artist);
    const QString newAlbum = chooseStr(original.album, meta.album);
    const QString newGenre = chooseStr(original.genre, meta.genre);
    const int newTrack = chooseInt(original.track, meta.track);
    const int newYear = chooseInt(original.year, meta.year);

    ref.tag()->setTitle(TagLib::String(newTitle.toUtf8().constData(), TagLib::String::UTF8));
    ref.tag()->setArtist(TagLib::String(newArtist.toUtf8().constData(), TagLib::String::UTF8));
    ref.tag()->setAlbum(TagLib::String(newAlbum.toUtf8().constData(), TagLib::String::UTF8));
    ref.tag()->setGenre(TagLib::String(newGenre.toUtf8().constData(), TagLib::String::UTF8));
    ref.tag()->setTrack(static_cast<unsigned int>(qMax(0, newTrack)));
    ref.tag()->setYear(static_cast<unsigned int>(qMax(0, newYear)));

    return ref.save();
}

bool AcoustIdWorker::applyResult(QSqlDatabase& db, const TrackInfo& track, const MetadataResult& meta, bool fillOnlyEmpty)
{
    QString newTitle = track.title;
    QString newAlbum = track.album;
    QString newGenre = track.genre;
    QString newArtist = track.artist;
    int newTrackNum = track.track;
    int newYear = track.year;

    auto chooseStr = [&](const QString& cur, const QString& found, bool allowUnknownReplace = true) {
        if (found.isEmpty()) return cur;
        if (fillOnlyEmpty) {
            if (cur.isEmpty()) return found;
            if (allowUnknownReplace && (cur == QStringLiteral("Unknown Artist") || cur == QStringLiteral("Unknown Track"))) return found;
            // also replace filename-as-title heuristic? if title equals basename of file
            if (allowUnknownReplace) {
                const QString base = QFileInfo(track.fileName).completeBaseName();
                if (!base.isEmpty() && cur == base) return found;
            }
            return cur;
        }
        return found;
    };
    auto chooseInt = [&](int cur, int found) {
        if (found <= 0) return cur;
        if (fillOnlyEmpty && cur > 0) return cur;
        return found;
    };

    newTitle = chooseStr(newTitle, meta.title, true);
    newAlbum = chooseStr(newAlbum, meta.album, false);
    newGenre = chooseStr(newGenre, meta.genre, false);
    newArtist = chooseStr(newArtist, meta.artist, true);
    newTrackNum = chooseInt(newTrackNum, meta.track);
    newYear = chooseInt(newYear, meta.year);

    int artistId = track.artistId;
    if (newArtist != track.artist && !newArtist.isEmpty()) {
        int newArtistId = 0;
        if (ensureArtist(db, newArtist, newArtistId)) {
            artistId = newArtistId;
        }
    }

    QSqlQuery uq(db);
    uq.prepare(QStringLiteral("UPDATE tracks SET artist_id=:artist_id, title=:title, album=:album, genre=:genre, track=:track, year=:year WHERE id=:id"));
    uq.bindValue(QStringLiteral(":artist_id"), artistId);
    uq.bindValue(QStringLiteral(":title"), newTitle);
    uq.bindValue(QStringLiteral(":album"), newAlbum);
    uq.bindValue(QStringLiteral(":genre"), newGenre);
    uq.bindValue(QStringLiteral(":track"), newTrackNum);
    uq.bindValue(QStringLiteral(":year"), newYear);
    uq.bindValue(QStringLiteral(":id"), track.id);
    if (!uq.exec()) {
        qWarning() << "Failed to update track metadata" << track.id << uq.lastError().text();
        // unique constraint conflicts may happen; try fallback without changing key fields too aggressively
        return false;
    }

    // write tags to file (DB and files as requested)
    TrackInfo updated = track;
    updated.title = newTitle;
    updated.album = newAlbum;
    updated.artist = newArtist;
    updated.genre = newGenre;
    updated.track = newTrackNum;
    updated.year = newYear;
    // for writing, pass original-vs-updated logic already resolved: write resolved values
    MetadataResult resolvedMeta = meta;
    resolvedMeta.title = newTitle;
    resolvedMeta.artist = newArtist;
    resolvedMeta.album = newAlbum;
    resolvedMeta.genre = newGenre;
    resolvedMeta.track = newTrackNum;
    resolvedMeta.year = newYear;
    writeFileTags(track, resolvedMeta, false);

    return true;
}

void AcoustIdWorker::processCollection()
{
    QSettings settings;
    const QString apiKey = settings.value(QStringLiteral("acoustid/apiKey")).toString().trimmed();
    const bool fillOnlyEmpty = settings.value(QStringLiteral("acoustid/fillOnlyEmpty"), true).toBool();

    if (apiKey.isEmpty()) {
        emit errorOccurred(tr("AcoustID API key is not set. Please set acoustid/apiKey in settings."));
        emit finished();
        return;
    }

    QProcess fpcheck;
    fpcheck.start(QStringLiteral("fpcalc"), { QStringLiteral("-version") });
    if (!fpcheck.waitForFinished(3000) || fpcheck.exitStatus() != QProcess::NormalExit) {
        emit errorOccurred(tr("fpcalc (Chromaprint) tool is not available. Please install chromaprint/fpcalc."));
        emit finished();
        return;
    }

    QSqlDatabase db = database();
    if (!db.isValid() || !db.isOpen()) {
        emit errorOccurred(tr("Cannot open music database"));
        emit finished();
        return;
    }

    QSqlQuery query(db);
    const QString sql = QStringLiteral(
        "SELECT tracks.id, tracks.artist_id, tracks.filename, tracks.title, tracks.album, "
        "COALESCE(artist.name, ''), COALESCE(tracks.genre,''), COALESCE(tracks.track,0), COALESCE(tracks.year,0) "
        "FROM tracks LEFT JOIN artist ON tracks.artist_id = artist.id");
    if (!query.exec(sql)) {
        emit errorOccurred(query.lastError().text());
        emit finished();
        return;
    }

    QList<TrackInfo> tracks;
    while (query.next()) {
        TrackInfo t;
        t.id = query.value(0).toInt();
        t.artistId = query.value(1).toInt();
        t.fileName = query.value(2).toString();
        t.title = query.value(3).toString();
        t.album = query.value(4).toString();
        t.artist = query.value(5).toString();
        t.genre = query.value(6).toString();
        t.track = query.value(7).toInt();
        t.year = query.value(8).toInt();
        tracks.append(t);
    }

    if (tracks.isEmpty()) {
        emit progressChanged(1.0f);
        emit finished();
        return;
    }

    const int total = tracks.size();
    for (int i = 0; i < total; ++i) {
        const TrackInfo& t = tracks.at(i);
        const FingerprintResult fp = fingerprint(t.fileName);
        if (fp.ok) {
            const MetadataResult meta = lookup(apiKey, fp);
            if (meta.ok) {
                applyResult(db, t, meta, fillOnlyEmpty);
            }
        }
        emit progressChanged(static_cast<float>(i + 1) / static_cast<float>(total));

        // simple rate limiting for AcoustID/MusicBrainz politeness
        QThread::msleep(350);
    }

    emit finished();
}

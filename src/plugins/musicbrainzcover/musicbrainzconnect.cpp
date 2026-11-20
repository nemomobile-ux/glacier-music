/*
 * Copyright (C) 2022 Chupligin Sergey <neochapay@gmail.com>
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

#include "musicbrainzconnect.h"
#include "downloader.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

MusicBrainzConnect::MusicBrainzConnect(QObject* parent)
    : QObject(parent)
{
    m_covers_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/covers";
    QDir covers(m_covers_dir);
    if (!covers.exists()) {
        covers.mkpath(m_covers_dir);
    }
}

void MusicBrainzConnect::getData(const QString artist, const QString title)
{
    if (!title.isEmpty() && !artist.isEmpty()) {
        Downloader* mbDownloader = new Downloader(QStringLiteral("https://musicbrainz.org/ws/2/recording?query=") + title + QStringLiteral("%20artist:") + artist + QStringLiteral("&fmt=json"), this);
        connect(mbDownloader, &Downloader::stringReady, this, &MusicBrainzConnect::dataReady);
        mbDownloader->loadData();
    } else {
        deleteLater();
    }
}

void MusicBrainzConnect::dataReady(QByteArray answer)
{
    QJsonDocument data_doc = QJsonDocument::fromJson(answer);
    QJsonObject data_obj = data_doc.object();
    QJsonArray recordingsArray = data_obj["recordings"].toArray();

    if (recordingsArray.isEmpty()) {
        emit answerNotCorrect();
        deleteLater();
        return;
    }

    QJsonObject songObject = recordingsArray.first().toObject();
    m_song.insert(QStringLiteral("title"), songObject[QStringLiteral("title")].toString());
    m_song.insert(QStringLiteral("id"), songObject[QStringLiteral("id")].toString());

    // TODO: Add artist info parse
    /*QJsonArray f_artistObject = songObject["artist-credit"].toArray();
    QJsonArray artistObject = f_artistObject[0].toArray();
    qDebug() << "----------";
    qDebug() << artistObject["artist"].toString();*/

    /*Load album data*/
    QJsonArray f_releases = songObject[QStringLiteral("releases")].toArray();
    if (f_releases.isEmpty()) {
        emit answerNotCorrect();
        deleteLater();
        return;
    }
    QJsonObject releases = f_releases.first().toObject();

    m_song.insert(QStringLiteral("release_id"), releases[QStringLiteral("id")].toString());
    m_song.insert(QStringLiteral("release_title"), releases[QStringLiteral("title")].toString());

    const QString releaseId = m_song.value(QStringLiteral("release_id"));
    if (releaseId.isEmpty()) {
        emit answerNotCorrect();
        deleteLater();
        return;
    }

    const QString coverPath = m_covers_dir + "/" + releaseId + ".jpg";
    QFile cover(coverPath);
    if (!cover.exists()) {
        emit downloadCover();
        loadCover(releaseId);
    } else {
        emit coverReady(coverPath);
        deleteLater();
    }
}

void MusicBrainzConnect::loadCover(QString releaseId)
{
    if (releaseId.isEmpty()) {
        deleteLater();
        return;
    }

    qDebug() << "Load cover form " << QStringLiteral("https://coverartarchive.org/release/") + releaseId;

    Downloader* cbDownloader = new Downloader(QStringLiteral("https://coverartarchive.org/release/") + releaseId, this);
    connect(cbDownloader, &Downloader::stringReady, this, &MusicBrainzConnect::coverNetworkData);
    cbDownloader->loadData();
}

void MusicBrainzConnect::coverNetworkData(QByteArray answer)
{
    QJsonDocument cover_doc = QJsonDocument::fromJson(answer);
    QJsonObject cover_obj = cover_doc.object();
    QJsonArray coversArray = cover_obj[QStringLiteral("images")].toArray();
    if (coversArray.isEmpty()) {
        deleteLater();
        return;
    }
    QJsonObject cover = coversArray.first().toObject();

    if (!cover[QStringLiteral("image")].toString().isEmpty()) {
        downloadCoverImage(cover[QStringLiteral("image")].toString());
    } else {
        deleteLater();
    }
}

void MusicBrainzConnect::downloadCoverImage(QString coverURL)
{
    qDebug() << "Start download " << coverURL;
    const QString saveFilePath = m_covers_dir + "/" + m_song.value(QStringLiteral("release_id")) + ".jpg";

    Downloader* imageDownloader = new Downloader(coverURL, this);
    connect(imageDownloader, &Downloader::stringReady, this, &MusicBrainzConnect::onFinishedDownloadCover);
    connect(imageDownloader, &Downloader::downloadProgress, this, &MusicBrainzConnect::downloadCoverProgress);
    imageDownloader->loadData();

    m_coverFile = new QFile(saveFilePath, this);
    if (!m_coverFile->open(QIODevice::WriteOnly)) {
        delete m_coverFile;
        m_coverFile = nullptr;
        deleteLater();
        return;
    }
}

void MusicBrainzConnect::onFinishedDownloadCover(QByteArray answer)
{
    const QString saveFilePath = m_covers_dir + "/" + m_song.value(QStringLiteral("release_id")) + ".jpg";

    if (answer.size() > 0 && m_coverFile) {
        m_coverFile->write(answer);
        m_coverFile->close();
        delete m_coverFile;
        m_coverFile = nullptr;
        emit coverReady(saveFilePath);
    } else {
        qDebug() << Q_FUNC_INFO << "Got empty answer";
        if (m_coverFile) {
            m_coverFile->close();
            m_coverFile->remove();
            delete m_coverFile;
            m_coverFile = nullptr;
        }
    }
    deleteLater();
}

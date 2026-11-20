/*
 * Copyright (C) 2022-2025 Chupligin Sergey <neochapay@gmail.com>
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

#include "localsourceplugin.h"

#include "dbadapter.h"
#include <QDebug>
#include <QThread>

LocalSourcePlugin::LocalSourcePlugin(QObject* parent)
    : m_tracksModel(nullptr)
    , m_collection(new Collection())
    , m_rescanTread(new QThread)
    , m_hasBack(false)
    , m_hasForward(false)
{
    m_tracksModel = new TracksModel();
    m_collection->moveToThread(m_rescanTread);

    connect(m_tracksModel, &TracksModel::modelReset, this, &LocalSourcePlugin::calcButtonStatus);
    connect(m_tracksModel, &TracksModel::rowsInserted, this, &LocalSourcePlugin::calcButtonStatus);
    connect(m_tracksModel, &TracksModel::currentIndexChanged, this, &LocalSourcePlugin::makeTrackPlayed);
    connect(m_collection, &Collection::rescanCollectionFinished, this, &LocalSourcePlugin::complementPlayList);
    connect(m_rescanTread, &QThread::started, m_collection, &Collection::rescanCollection);

    m_rescanTread->start();
}

LocalSourcePlugin::~LocalSourcePlugin()
{
    if (m_rescanTread) {
        m_rescanTread->quit();
        m_rescanTread->wait();
        delete m_rescanTread;
        m_rescanTread = nullptr;
    }

    if (m_collection) {
        delete m_collection;
        m_collection = nullptr;
    }

    delete m_tracksModel;
    m_tracksModel = nullptr;
}

bool LocalSourcePlugin::hasBack()
{
    return m_hasBack;
}

void LocalSourcePlugin::setHasBack(bool hasBack)
{
}

bool LocalSourcePlugin::hasForward()
{
    return m_hasForward;
}

void LocalSourcePlugin::setHasForward(bool hasForward)
{
}

TracksModel* LocalSourcePlugin::tracksModel()
{
    return m_tracksModel;
}

void LocalSourcePlugin::loadPlaylist(PlayMode mode, QString param)
{
    Q_UNUSED(mode)
    Q_UNUSED(param)
    loadCurrentPlayList();
    complementPlayList();
    calcButtonStatus();
}

void LocalSourcePlugin::clearPlaylist()
{
    QSqlDatabase db = dbAdapter::instance().getDatabase();
    QSqlQuery query(db);
    if (query.exec("DELETE FROM playlist WHERE time = 0")) {
        m_tracksModel->reset();
    }
}

void LocalSourcePlugin::calcButtonStatus()
{
    if (!m_tracksModel) {
        return;
    }

    const int currentIndex = m_tracksModel->currentIndex();
    const bool hasBack = currentIndex > 0;
    const bool hasForward = currentIndex >= 0 && currentIndex < m_tracksModel->rowCount() - 1;

    if (hasBack != m_hasBack) {
        m_hasBack = hasBack;
        emit hasBackChanged();
    }

    if (hasForward != m_hasForward) {
        m_hasForward = hasForward;
        emit hasForwardChanged();
    }

}

void LocalSourcePlugin::loadCurrentPlayList()
{
    QSqlDatabase db = dbAdapter::instance().getDatabase();
    QSqlQuery query(db);

    const QString queryString = QStringLiteral(
        "SELECT tracks.fileName, COALESCE(tracks.gain, 1.0) FROM playlist "
        "INNER JOIN tracks ON playlist.song_id = tracks.id "
        "WHERE time = 0 "
        "ORDER by playlist.id ASC");

    bool ok = query.exec(queryString);
    if (!ok) {
        qDebug() << query.lastQuery() << query.lastError().text();
    } else {
        while (query.next()) {
            Track* track = new Track(query.value(0).toString());
            if (track != nullptr) {
                track->setGain(query.value(1).toDouble());
                m_tracksModel->addTrack(track);
            }
        }
    }
}

void LocalSourcePlugin::complementPlayList()
{
    if (!m_tracksModel) {
        return;
    }

    if (m_tracksModel->rowCount() < 20) {
        QString fileName;

        QSqlDatabase db = dbAdapter::instance().getDatabase();
        QSqlQuery query(db);

        const int limit = 20 - m_tracksModel->rowCount();

        Track* currentTrack = m_tracksModel->getTrack(m_tracksModel->currentIndex());
        if (currentTrack != nullptr) {
            fileName = currentTrack->getFileName();
        }

        bool ok = false;
        if (fileName.isEmpty()) {
            ok = query.exec(QStringLiteral(
                                "SELECT filename, COALESCE(gain, 1.0) FROM tracks "
                                "ORDER BY RANDOM() LIMIT %1")
                                .arg(limit));
        } else {
            query.prepare(QStringLiteral(
                "SELECT filename, COALESCE(gain, 1.0) FROM tracks "
                "WHERE filename <> :filename "
                "ORDER BY RANDOM() LIMIT :limit"));
            query.bindValue(QStringLiteral(":filename"), fileName);
            query.bindValue(QStringLiteral(":limit"), limit);
            ok = query.exec();
        }
        if (!ok) {
            qDebug() << query.lastQuery() << query.lastError().text();
        } else {
            while (query.next()) {
                Track* track = new Track(query.value(0).toString());
                track->setGain(query.value(1).toDouble());
                m_tracksModel->addTrack(track);
            }
        }
    }
}

void LocalSourcePlugin::makeTrackPlayed(int id)
{
    Track* currentTrack = m_tracksModel->getTrack(id);
    if (currentTrack == nullptr) {
        return;
    }
    QString currentTrackFileName = currentTrack->getFileName();

    QSqlDatabase db = dbAdapter::instance().getDatabase();
    QSqlQuery query(db);

    query.prepare(QStringLiteral(
        "UPDATE playlist SET time = :time "
        "WHERE id = ("
        "SELECT playlist.id FROM playlist "
        "INNER JOIN tracks ON playlist.song_id = tracks.id "
        "WHERE playlist.time = 0 AND tracks.fileName = :filename "
        "ORDER BY playlist.id ASC "
        "LIMIT 1)"));
    query.bindValue(QStringLiteral(":time"), QDateTime::currentMSecsSinceEpoch());
    query.bindValue(QStringLiteral(":filename"), currentTrackFileName);
    const bool ok = query.exec();
    if (!ok) {
        qDebug() << query.lastQuery() << query.lastError().text();
    }

    calcButtonStatus();
}

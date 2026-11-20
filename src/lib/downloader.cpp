/*
 * Copyright (C) 2021-2022 Chupligin Sergey <neochapay@gmail.com>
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

#include "downloader.h"

#include <QNetworkRequest>

Downloader::Downloader(QString urlString, QObject* parent)
    : QObject(parent)
    , m_response(nullptr)
    , m_manager(new QNetworkAccessManager(this))
{
    connect(m_manager, &QNetworkAccessManager::finished, this, &Downloader::dataReady);

    QUrl url(urlString);
    if (url.isValid()) {
        m_url = url;
    } else {
        emit urlNotValid();
    }
}

void Downloader::loadData()
{
    if (m_url.isEmpty()) {
        return;
    }

    QNetworkRequest request(m_url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    request.setRawHeader("User-Agent", "Glacier music player");
    m_response = m_manager->get(request);

    connect(m_response, &QNetworkReply::downloadProgress, this, &Downloader::onDownloadProgress);
}

void Downloader::dataReady(QNetworkReply* reply)
{
    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << reply->errorString();
    }

    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 307 || reply->rawHeaderList().contains("Location")) {
        QUrl redirectUrl = reply->header(QNetworkRequest::LocationHeader).toUrl();
        if (redirectUrl.isRelative()) {
            redirectUrl = reply->url().resolved(redirectUrl);
        }
        QNetworkRequest req(redirectUrl);
        req.setRawHeader("User-Agent", "Glacier music player");
        m_response = m_manager->get(req);
        connect(m_response, &QNetworkReply::downloadProgress, this, &Downloader::onDownloadProgress);
        reply->deleteLater();
        return;
    }

    emit stringReady(reply->readAll());
    reply->deleteLater();
}

void Downloader::onDownloadProgress(qint64 bytesRead, qint64 bytesTotal)
{
    if (bytesTotal > 0) {
        float progress = static_cast<float>(bytesRead) / static_cast<float>(bytesTotal) * 100.0f;
        emit downloadProgress(progress);
    } else {
        emit downloadProgress(100);
    }
}

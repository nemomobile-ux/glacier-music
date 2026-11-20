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

#ifndef GLACIERMUSICPLAYER_H
#define GLACIERMUSICPLAYER_H

#include <QMediaPlayer>
#include <QObject>
#include <QSettings>

#include "coverpluginmanager.h"
#include "musicsourceplugin.h"
#include "tracksmodel.h"

class SourcePluginManager;

class GlacierMusicPlayer : public QMediaPlayer {
    Q_OBJECT
    Q_PROPERTY(bool firstRun READ firstRun CONSTANT)
    Q_PROPERTY(QImage cover READ cover NOTIFY coverChanged)

    Q_PROPERTY(bool hasBack READ hasBack NOTIFY hasBackChanged)
    Q_PROPERTY(bool hasForward READ hasForward NOTIFY hasForwardChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(QMediaPlayer::PlaybackState state READ playbackState NOTIFY playbackStateChanged)

    Q_PROPERTY(QAbstractListModel* trackModel READ trackModel NOTIFY trackModelChanged)

public:
    explicit GlacierMusicPlayer(QObject* parent = nullptr);
    ~GlacierMusicPlayer();
    bool firstRun() { return false; }

    QImage cover();

    bool hasBack() { return m_hasBack; }
    bool hasForward() { return m_hasForward; }
    qreal volume() const;

    Q_INVOKABLE void playPrev();
    Q_INVOKABLE void playForward();
    Q_INVOKABLE void playPause();

    Q_INVOKABLE QAbstractListModel* trackModel();

public slots:
    void setVolume(qreal volume);

signals:
    void noMusicFiles();
    void noSourcePlugins();
    void coverChanged();

    void hasBackChanged();
    void hasForwardChanged();
    void volumeChanged();

    void trackModelChanged(int currentIndex);

private slots:
    void onHasBackChanged();
    void onHasForwardChanged();
    void onCurrectTrackChanged(int currentIndex);
    void onTrackAddedToPlayList(const QModelIndex& parent, int first, int last);
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void tryRestoreSavedTrack();

private:
    void updateEffectiveVolume();

    QSettings* m_settings;

    QImage m_cover;
    QAudioOutput* m_audioOutput;

    MusicSourcePlugin* m_sourcePlugin;
    CoverPluginManager* m_coverPlugin;

    bool m_hasBack;
    bool m_hasForward;
    bool m_playing;

    QString m_source;
    TracksModel* m_trackModel;
    SourcePluginManager* m_sourceManager;

    qreal m_userVolume;
    qreal m_currentTrackGain;

    QString m_restoreTrackPath;
    qint64 m_restorePosition;
    qint64 m_pendingSeekPosition;
    bool m_hasPendingRestore;
};

#endif // GLACIERMUSICPLAYER_H

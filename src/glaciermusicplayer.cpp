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

#include <QAudioOutput>
#include <QUrl>
#include <QtGlobal>

#include "coversourceplugin.h"
#include "glaciermusicplayer.h"
#include "sourcepluginmanager.h"

GlacierMusicPlayer::GlacierMusicPlayer(QObject* parent)
    : QMediaPlayer(parent)
    , m_settings(new QSettings(this))
    , m_cover(QImage(QStringLiteral("/usr/share/glacier-music/images/cover.png")))
    , m_audioOutput(new QAudioOutput(this))
    , m_sourcePlugin(nullptr)
    , m_coverPlugin(nullptr)
    , m_hasBack(false)
    , m_hasForward(false)
    , m_playing(false)
    , m_source()
    , m_trackModel(nullptr)
    , m_sourceManager(new SourcePluginManager(this))
    , m_userVolume(1.0)
    , m_currentTrackGain(1.0)
    , m_restorePosition(0)
    , m_pendingSeekPosition(-1)
    , m_hasPendingRestore(false)
{
    if (m_sourceManager->getPlugins().empty()) {
        qWarning() << "dont have sources plugin";
        return;
    }

    m_coverPlugin = new CoverPluginManager(this);
    if (m_coverPlugin->getPlugins().empty()) {
        qWarning() << "Can`t load covers plugin";
    }

    setAudioOutput(m_audioOutput);

    //    setAudioRole(QAudio::MusicRole);

    //@todo: Fixup loading plugin
    m_sourcePlugin = m_sourceManager->getPluginById(QStringLiteral("localsource"));
    if (!m_sourcePlugin) {
        qWarning() << "Local source plugin not found";
        return;
    }

    m_trackModel = m_sourcePlugin->tracksModel();
    if (!m_trackModel) {
        qWarning() << "Tracks model is null";
        return;
    }

    qreal savedVolume = m_settings->value(QStringLiteral("volume"), 1.0).toReal();
    if (savedVolume > 1.0) {
        savedVolume /= 100.0;
    }
    m_userVolume = qBound<qreal>(0.0, savedVolume, 1.0);
    updateEffectiveVolume();

    m_restoreTrackPath = m_settings->value(QStringLiteral("currentTrack")).toString();
    m_restorePosition = m_settings->value(QStringLiteral("position"), m_settings->value(QStringLiteral("seek"), 0)).toLongLong();
    m_hasPendingRestore = !m_restoreTrackPath.isEmpty();

    connect(m_sourcePlugin, &MusicSourcePlugin::hasBackChanged, this, &GlacierMusicPlayer::onHasBackChanged);
    connect(m_sourcePlugin, &MusicSourcePlugin::hasForwardChanged, this, &GlacierMusicPlayer::onHasForwardChanged);
    connect(m_trackModel, &TracksModel::currentIndexChanged, this, &GlacierMusicPlayer::onCurrectTrackChanged);
    connect(m_trackModel, &TracksModel::rowsInserted, this, &GlacierMusicPlayer::onTrackAddedToPlayList);
    connect(m_trackModel, &TracksModel::modelReset, this, &GlacierMusicPlayer::tryRestoreSavedTrack);
    connect(this, &QMediaPlayer::mediaStatusChanged, this, &GlacierMusicPlayer::onMediaStatusChanged);
}

GlacierMusicPlayer::~GlacierMusicPlayer()
{
    m_settings->setValue(QStringLiteral("volume"), m_userVolume);

    if (m_trackModel) {
        Track* currentTrack = m_trackModel->getTrack(m_trackModel->currentIndex());
        if (currentTrack) {
            m_settings->setValue(QStringLiteral("currentTrack"), currentTrack->getFileName());
        } else {
            m_settings->remove(QStringLiteral("currentTrack"));
        }
    }

    const qint64 pos = position();
    m_settings->setValue(QStringLiteral("position"), pos);
    m_settings->setValue(QStringLiteral("seek"), pos);
    m_settings->setValue(QStringLiteral("playbackState"), playbackState());
    m_settings->sync();
}

QImage GlacierMusicPlayer::cover()
{
    return m_cover;
}

void GlacierMusicPlayer::playPrev()
{
    if (!m_trackModel) {
        return;
    }
    m_trackModel->setCurrentIndex(m_trackModel->currentIndex() - 1);
}

void GlacierMusicPlayer::playForward()
{
    if (!m_trackModel) {
        return;
    }
    m_trackModel->setCurrentIndex(m_trackModel->currentIndex() + 1);
}

void GlacierMusicPlayer::playPause()
{
    if (!m_trackModel || !m_sourcePlugin) {
        return;
    }

    if (playbackState() == PlaybackState::PlayingState) {
        pause();
        m_playing = false;
    } else {
        if (m_trackModel->rowCount() == 0) {
            m_sourcePlugin->loadPlaylist(MusicSourcePlugin::PlayMode::Random);
            if (m_trackModel->rowCount() > 0 && m_trackModel->currentIndex() == -1) {
                m_trackModel->setCurrentIndex(0);
            }
        } else if (m_trackModel->currentIndex() == -1) {
            m_trackModel->setCurrentIndex(0);
        } else {
            m_playing = true;
            play();
        }
    }
}

qreal GlacierMusicPlayer::volume() const
{
    return m_userVolume * 100.0;
}

void GlacierMusicPlayer::setVolume(qreal volume)
{
    if (volume > 1.0) {
        volume /= 100.0;
    }
    volume = qBound<qreal>(0.0, volume, 1.0);
    if (qFuzzyCompare(m_userVolume, volume)) {
        return;
    }
    m_userVolume = volume;
    updateEffectiveVolume();
    emit volumeChanged();
}

void GlacierMusicPlayer::updateEffectiveVolume()
{
    if (!m_audioOutput) {
        return;
    }
    const qreal effectiveVolume = qBound<qreal>(0.0, m_userVolume * m_currentTrackGain, 1.0);
    m_audioOutput->setVolume(effectiveVolume);
}

QAbstractListModel* GlacierMusicPlayer::trackModel()
{
    return m_trackModel;
}

void GlacierMusicPlayer::onHasBackChanged()
{
    if (!m_sourcePlugin) {
        return;
    }
    const bool newHasBack = m_sourcePlugin->hasBack();
    if (m_hasBack != newHasBack) {
        m_hasBack = newHasBack;
        emit hasBackChanged();
    }
}

void GlacierMusicPlayer::onHasForwardChanged()
{
    if (!m_sourcePlugin) {
        return;
    }
    const bool newHasForward = m_sourcePlugin->hasForward();
    if (m_hasForward != newHasForward) {
        m_hasForward = newHasForward;
        emit hasForwardChanged();
    }
}

void GlacierMusicPlayer::onCurrectTrackChanged(int currentIndex)
{
    if (!m_trackModel) {
        return;
    }

    Track* currentTrack = m_trackModel->getTrack(currentIndex);
    if (currentTrack != nullptr) {
        m_cover = currentTrack->cover();
        emit coverChanged();
        m_currentTrackGain = currentTrack->gain();
        updateEffectiveVolume();
        setSource(QUrl::fromLocalFile(currentTrack->getFileName()));

        if (m_hasPendingRestore && currentTrack->getFileName() == m_restoreTrackPath) {
            m_hasPendingRestore = false;
            m_playing = false;
            m_pendingSeekPosition = m_restorePosition;
        } else {
            m_pendingSeekPosition = -1;
            m_playing = true;
            play();
        }
    } else {
        qWarning() << "Wrong track!" << currentIndex;
    }
}

void GlacierMusicPlayer::tryRestoreSavedTrack()
{
    if (!m_hasPendingRestore || !m_trackModel) {
        return;
    }

    for (int i = 0; i < m_trackModel->rowCount(); ++i) {
        Track* track = m_trackModel->getTrack(i);
        if (track && track->getFileName() == m_restoreTrackPath) {
            m_trackModel->setCurrentIndex(i);
            return;
        }
    }
}

void GlacierMusicPlayer::onTrackAddedToPlayList(const QModelIndex& parent, int first, int last)
{
    Q_UNUSED(parent)

    if (!m_trackModel) {
        return;
    }

    if (first < 0) {
        first = 0;
    }

    for (int i = first; i <= last; i++) {
        Track* addedTrack = m_trackModel->getTrack(i);
        if (addedTrack != nullptr && m_coverPlugin) {
            const auto plugins = m_coverPlugin->getPlugins();
            for (MusicCoverPlugin* plugin : plugins) {
                if (plugin) {
                    plugin->getCover(addedTrack);
                }
            }
        }
    }

    if (m_hasPendingRestore) {
        for (int i = first; i <= last; i++) {
            Track* addedTrack = m_trackModel->getTrack(i);
            if (addedTrack && addedTrack->getFileName() == m_restoreTrackPath) {
                m_trackModel->setCurrentIndex(i);
                return;
            }
        }
        return;
    }

    if (first == 0 && m_trackModel->currentIndex() == -1) {
        m_trackModel->setCurrentIndex(0);
    }
}

void GlacierMusicPlayer::onMediaStatusChanged(MediaStatus status)
{
    if (m_pendingSeekPosition >= 0
        && (status == MediaStatus::LoadedMedia || status == MediaStatus::BufferedMedia)) {
        setPosition(m_pendingSeekPosition);
        m_pendingSeekPosition = -1;
    }

    if (m_playing && status == MediaStatus::EndOfMedia) {
        playForward();
    }
}

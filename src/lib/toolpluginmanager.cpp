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

#include "toolpluginmanager.h"

#include <QDir>
#include <QPluginLoader>

ToolPluginManager::ToolPluginManager(QObject* parent)
    : QObject(parent)
{
    QDir pluginsDir(QStringLiteral("/usr/lib/glacier-music/plugin/tools"));
    const QStringList pluginsLibList = pluginsDir.entryList(QDir::Files);

    for (const QString& file : pluginsLibList) {
        QPluginLoader* pluginLoader = new QPluginLoader(pluginsDir.absoluteFilePath(file), this);
        QObject* plugin = pluginLoader->instance();
        if (plugin) {
            MusicToolPlugin* toolPlugin = qobject_cast<MusicToolPlugin*>(plugin);
            if (toolPlugin != nullptr) {
                m_pluginList.push_back(toolPlugin);
                continue;
            }
        }
        delete pluginLoader;
    }
}

QVariantList ToolPluginManager::availablePlugins() const
{
    QVariantList plugins;
    plugins.reserve(m_pluginList.size());
    for (MusicToolPlugin* plugin : m_pluginList) {
        if (plugin && plugin->enabled()) {
            plugins.append(QVariant::fromValue<QObject*>(plugin));
        }
    }
    return plugins;
}

MusicToolPlugin* ToolPluginManager::getPluginById(const QString& id) const
{
    for (MusicToolPlugin* plugin : m_pluginList) {
        if (plugin && plugin->id() == id) {
            return plugin;
        }
    }
    return nullptr;
}

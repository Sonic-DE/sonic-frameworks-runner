/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "action.h"
#include "ipcrunnerservice.h"

#include <QDataStream>
#include <QIODevice>

namespace KRunner {
// In KRunner itself, so QList's streaming finds them by argument-dependent lookup.
inline QDataStream& operator<<(QDataStream& stream, const KRunner::Action& action)
{
    return stream << action.id() << action.iconSource() << action.text();
}

inline QDataStream& operator>>(QDataStream& stream, KRunner::Action& action)
{
    QString id;
    QString iconSource;
    QString text;
    stream >> id >> iconSource >> text;
    action = KRunner::Action(id, iconSource, text);
    return stream;
}

inline QDataStream& operator<<(QDataStream& stream, const IpcRunnerService::Match& match)
{
    return stream << match.id << match.text << match.subtext << match.iconName << match.category << match.urls << match.actionIds
                  << qint32(match.categoryRelevance) << double(match.relevance) << match.multiLine;
}

inline QDataStream& operator>>(QDataStream& stream, IpcRunnerService::Match& match)
{
    qint32 categoryRelevance = 0;
    double relevance = 0;
    stream >> match.id >> match.text >> match.subtext >> match.iconName >> match.category >> match.urls >> match.actionIds >> categoryRelevance >> relevance
        >> match.multiLine;
    match.categoryRelevance = categoryRelevance;
    match.relevance = relevance;
    return stream;
}

// The messages between the launcher's IpcRunner and a runner program's IpcRunnerService.
// Each request is one frame and gets one reply frame of the same type.
namespace IpcRunnerProtocol {
    // Raise on any incompatible change.
    constexpr quint16 Version = 1;

    enum Type : quint32 {
        RequestActions = 1, // request: empty; reply: QList<Action>
        RequestMatch = 2, // request: QString query; reply: QList<IpcRunnerService::Match>
        RequestRun = 3, // request: QString matchId, QString actionId, QString activationToken; reply: empty
        RequestTeardown = 4, // request: empty; reply: empty
    };

    constexpr QDataStream::Version StreamVersion = QDataStream::Qt_6_0;

    template <typename... Values>
    QByteArray encode(const Values&... values)
    {
        QByteArray data;
        QDataStream stream(&data, QIODevice::WriteOnly);
        stream.setVersion(StreamVersion);
        (stream << ... << values);
        return data;
    }

    template <typename... Values>
    bool decode(const QByteArray& data, Values&... values)
    {
        QDataStream stream(data);
        stream.setVersion(StreamVersion);
        (stream >> ... >> values);
        return stream.status() == QDataStream::Ok;
    }
}
}

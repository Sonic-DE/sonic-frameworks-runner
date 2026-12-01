/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "ipcrunner_p.h"
#include "ipcrunnerprotocol_p.h"

#include <KRunner/QueryMatch>
#include <KRunner/RunnerContext>

#include <Sonic/Ipc/Client>
#include <Sonic/Ipc/Service>
#include <Sonic/Logging/Logging>

#include <QDeadlineTimer>
#include <QThread>

#include <algorithm>

SONIC_LOGGING_COMPONENT("org.sonicde.frameworks.runner")

namespace KRunner {
using namespace IpcRunnerProtocol;

namespace {
    // Starting a runner program can take a moment; once it runs, answers come at once.
    constexpr int StartTimeoutMs = 3000;
    constexpr int RequestTimeoutMs = 1500;
}

IpcRunner::IpcRunner(QObject* parent, const KPluginMetaData& data)
    : KRunner::AbstractRunner(parent, data)
    , m_service(data.value(QStringLiteral("X-Sonic-Ipc-Service")))
    , m_hasUniqueResults(data.value(QStringLiteral("X-Plasma-Runner-Unique-Results"), false))
    , m_debounceMs(std::max(0, data.value(QStringLiteral("X-Sonic-Runner-Debounce-Ms"), 0)))
{
    if (m_service.isEmpty()) {
        sonicWarning() << "runner" << data.pluginId() << "names no X-Sonic-Ipc-Service";
    }
    connect(this, &AbstractRunner::teardown, this, [this]() {
        if (m_matchWasCalled) {
            request(RequestTeardown, {}, RequestTimeoutMs);
        }
        m_actionsRequested = false;
        m_matchWasCalled = false;
    });
}

std::optional<QByteArray> IpcRunner::request(quint32 type, const QByteArray& payload, int timeoutMs)
{
    QString error;
    if (!Sonic::Ipc::Service::ensureRunning(m_service, StartTimeoutMs, &error)) {
        sonicWarning() << "runner service" << m_service << "unavailable:" << error;
        return std::nullopt;
    }
    const std::optional<Sonic::Ipc::Frame> reply = Sonic::Ipc::Client::request(Sonic::Ipc::Service::socketPath(m_service), type, payload, Version, timeoutMs, &error);
    if (!reply || reply->type != type) {
        sonicWarning() << "runner service" << m_service << "request" << type << "failed:" << error;
        return std::nullopt;
    }
    return reply->payload;
}

void IpcRunner::match(KRunner::RunnerContext& context)
{
    if (m_service.isEmpty()) {
        return;
    }
    // The next keystroke invalidates this context, so a query only reaches the service once typing pauses.
    if (m_debounceMs > 0) {
        const QDeadlineTimer deadline(m_debounceMs);
        while (!deadline.hasExpired()) {
            QThread::msleep(std::min<qint64>(50, std::max<qint64>(1, deadline.remainingTime())));
            if (!context.isValid()) {
                return;
            }
        }
    }
    m_matchWasCalled = true;

    if (!m_actionsRequested) {
        m_actionsRequested = true;
        if (const std::optional<QByteArray> reply = request(RequestActions, {}, RequestTimeoutMs)) {
            if (!decode(*reply, m_actions)) {
                sonicWarning() << "malformed actions from" << m_service;
                m_actions.clear();
            }
        }
    }

    const std::optional<QByteArray> reply = request(RequestMatch, encode(context.query()), RequestTimeoutMs);
    QList<IpcRunnerService::Match> remoteMatches;
    if (!reply || !decode(*reply, remoteMatches) || !context.isValid()) {
        return;
    }

    QList<KRunner::QueryMatch> matches;
    matches.reserve(remoteMatches.size());
    for (const IpcRunnerService::Match& remote : std::as_const(remoteMatches)) {
        KRunner::QueryMatch match(this);
        match.setId(remote.id);
        match.setText(remote.text);
        match.setSubtext(remote.subtext);
        match.setIconName(remote.iconName);
        match.setMatchCategory(remote.category);
        match.setUrls(remote.urls);
        match.setCategoryRelevance(remote.categoryRelevance);
        match.setRelevance(remote.relevance);
        match.setMultiLine(remote.multiLine);
        if (remote.actionIds.isEmpty()) {
            match.setActions(m_actions);
        } else {
            KRunner::Actions requested;
            for (const KRunner::Action& action : std::as_const(m_actions)) {
                if (remote.actionIds.contains(action.id())) {
                    requested << action;
                }
            }
            match.setActions(requested);
        }
        matches << match;
    }
    context.addMatches(matches);
}

void IpcRunner::run(const KRunner::RunnerContext& /*context*/, const KRunner::QueryMatch& match)
{
    // QueryMatch::setId() prefixes the runner ID and '_' unless results are unique.
    const QString matchId = m_hasUniqueResults ? match.id() : match.id().mid(id().length() + 1);
    const QString actionId = match.selectedAction() ? match.selectedAction().id() : QString();
    request(RequestRun, encode(matchId, actionId, QString()), RequestTimeoutMs);
}
}

#include "moc_ipcrunner_p.cpp"

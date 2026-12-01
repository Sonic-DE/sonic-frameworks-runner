/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include <KRunner/AbstractRunner>
#include <KRunner/Action>

#include <optional>

namespace KRunner {
/*
 * A runner in its own program, reached over Sonic IPC (X-Plasma-API=SonicIpc). It lives in its own
 * thread like a C++ runner, so match() may block: the service is started on demand and each request
 * waits for its reply.
 */
class IpcRunner : public KRunner::AbstractRunner {
    Q_OBJECT
public:
    explicit IpcRunner(QObject* parent, const KPluginMetaData& data);

    void match(KRunner::RunnerContext& context) override;
    void run(const KRunner::RunnerContext& context, const KRunner::QueryMatch& match) override;

private:
    std::optional<QByteArray> request(quint32 type, const QByteArray& payload, int timeoutMs);

    const QString m_service;
    const bool m_hasUniqueResults;
    // X-Sonic-Runner-Debounce-Ms: how long typing must pause before a query is sent.
    const int m_debounceMs;
    KRunner::Actions m_actions;
    bool m_actionsRequested = false;
    bool m_matchWasCalled = false;
};
}

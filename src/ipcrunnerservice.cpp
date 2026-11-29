/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "ipcrunnerservice.h"
#include "ipcrunnerprotocol_p.h"

#include <Sonic/Ipc/Connection>
#include <Sonic/Ipc/Server>
#include <Sonic/Logging/Log>

namespace KRunner {
using namespace IpcRunnerProtocol;

class IpcRunnerServicePrivate {
public:
    QString serviceName;
    Sonic::Ipc::Server server;
};

IpcRunnerService::IpcRunnerService(const QString& serviceName, QObject* parent)
    : QObject(parent)
    , d(new IpcRunnerServicePrivate)
{
    d->serviceName = serviceName;
    connect(&d->server, &Sonic::Ipc::Server::newConnection, this, [this](Sonic::Ipc::Connection* connection) {
        connect(connection, &Sonic::Ipc::Connection::frameReceived, this, [this, connection](quint32 type, const QByteArray& payload) {
            switch (type) {
            case RequestActions:
                connection->send(type, encode(actions()));
                return;
            case RequestMatch: {
                QString query;
                if (!decode(payload, query)) {
                    sonicWarning() << "malformed match request for" << d->serviceName;
                    connection->send(type, encode(QList<IpcRunnerService::Match>()));
                    return;
                }
                connection->send(type, encode(match(query)));
                return;
            }
            case RequestRun: {
                QString matchId;
                QString actionId;
                QString activationToken;
                if (decode(payload, matchId, actionId, activationToken)) {
                    run(matchId, actionId, activationToken);
                } else {
                    sonicWarning() << "malformed run request for" << d->serviceName;
                }
                connection->send(type, {});
                return;
            }
            case RequestTeardown:
                teardown();
                connection->send(type, {});
                return;
            default:
                sonicWarning() << "unknown request" << type << "for" << d->serviceName;
                connection->send(type, {});
            }
        });
    });
}

IpcRunnerService::~IpcRunnerService() = default;

bool IpcRunnerService::listen()
{
    if (!d->server.listenService(d->serviceName, Sonic::Ipc::Server::Access::User, Version)) {
        sonicWarning() << "runner service" << d->serviceName << "not listening:" << d->server.errorString();
        return false;
    }
    return true;
}

KRunner::Actions IpcRunnerService::actions()
{
    return {};
}

void IpcRunnerService::teardown()
{
}
}

#include "moc_ipcrunnerservice.cpp"

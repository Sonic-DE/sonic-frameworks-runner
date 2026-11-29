/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "krunner_export.h"

#include <KRunner/Action>

#include <QList>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

#include <memory>

namespace KRunner {
class IpcRunnerServicePrivate;

/*!
 * \class KRunner::IpcRunnerService
 * \inheaderfile KRunner/IpcRunnerService
 * \inmodule KRunner
 *
 * \brief Base class for a runner that runs as its own program and answers over Sonic IPC.
 *
 * The program subclasses it, calls listen() and runs its event loop. The runner's metadata,
 * a \c .desktop file in \c{krunner/ipcplugins}, names the service with
 * \c{X-Plasma-API=SonicIpc} and \c{X-Sonic-Ipc-Service=<name>}; the program installs a Sonic IPC
 * service file for the same name, so it starts the first time it's needed and runs once.
 */
class KRUNNER_EXPORT IpcRunnerService : public QObject {
    Q_OBJECT
public:
    /*!
     * One result. \c id is passed back to run(); \c actionIds limits the actions shown to those
     * from actions() (empty: all of them).
     */
    struct Match {
        QString id;
        QString text;
        QString subtext;
        QString iconName;
        QString category;
        QList<QUrl> urls;
        QStringList actionIds;
        int categoryRelevance = 0;
        qreal relevance = 0;
        bool multiLine = false;
    };

    /*!
     * Creates the service \a serviceName with the given \a parent.
     */
    explicit IpcRunnerService(const QString& serviceName, QObject* parent = nullptr);
    ~IpcRunnerService() override;

    /*!
     * Starts answering requests. Returns false when another copy already runs or the socket
     * can't be created; the program should then exit.
     */
    bool listen();

    /*!
     * The results for \a query.
     */
    virtual QList<Match> match(const QString& query) = 0;
    /*!
     * Runs the result \a matchId, with \a actionId when the user chose one of actions().
     * \a activationToken lets a started window take focus.
     */
    virtual void run(const QString& matchId, const QString& actionId, const QString& activationToken) = 0;
    /*!
     * The actions offered on results.
     */
    virtual KRunner::Actions actions();
    /*!
     * Called when the user closes the launcher, to drop anything kept while typing.
     */
    virtual void teardown();

private:
    std::unique_ptr<IpcRunnerServicePrivate> d;
};
}

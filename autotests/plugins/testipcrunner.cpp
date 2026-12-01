/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

// A runner program for IpcRunnerTest: answers "foo" with two results, records each query and run in
// a file and quits on teardown.

#include <KRunner/IpcRunnerService>

#include <QCoreApplication>
#include <QFile>
#include <QTimer>

class TestIpcRunner : public KRunner::IpcRunnerService {
public:
    TestIpcRunner(const QString& runsFile)
        : KRunner::IpcRunnerService(QStringLiteral("org.sonicde.test.ipcrunner"))
        , m_runsFile(runsFile)
    {
    }

    QList<Match> match(const QString& query) override
    {
        QFile queries(m_runsFile + QStringLiteral(".queries"));
        if (queries.open(QIODevice::Append)) {
            queries.write(query.toUtf8() + '\n');
        }
        if (query != QLatin1String("foo")) {
            return {};
        }
        Match first;
        first.id = QStringLiteral("first");
        first.text = QStringLiteral("Foo one");
        first.subtext = QStringLiteral("~/folder");
        first.iconName = QStringLiteral("document");
        first.category = QStringLiteral("Files");
        first.urls = {QUrl::fromLocalFile(QStringLiteral("/tmp/foo-one"))};
        first.relevance = 0.8;
        Match second;
        second.id = QStringLiteral("second");
        second.text = QStringLiteral("Foo two");
        second.actionIds = {QStringLiteral("open-folder")};
        second.relevance = 0.5;
        return {first, second};
    }

    void run(const QString& matchId, const QString& actionId, const QString& /*activationToken*/) override
    {
        QFile runs(m_runsFile);
        if (runs.open(QIODevice::Append)) {
            runs.write(QStringLiteral("%1|%2\n").arg(matchId, actionId).toUtf8());
        }
    }

    KRunner::Actions actions() override
    {
        return {KRunner::Action(QStringLiteral("open-folder"), QStringLiteral("folder"), QStringLiteral("Open Folder")),
            KRunner::Action(QStringLiteral("copy"), QStringLiteral("edit-copy"), QStringLiteral("Copy"))};
    }

    void teardown() override
    {
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    }

private:
    QString m_runsFile;
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() < 2) {
        return 2;
    }
    TestIpcRunner runner(app.arguments().at(1));
    if (!runner.listen()) {
        return 1;
    }
    return app.exec();
}

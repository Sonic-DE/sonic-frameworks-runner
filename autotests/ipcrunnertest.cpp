/*
    SPDX-FileCopyrightText: 2026 SonicDE contributors

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include <KRunner/QueryMatch>
#include <KRunner/RunnerManager>

#include <Sonic/Ipc/Service>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class IpcRunnerTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void testMatch();
    void testActions();
    void testRun();
    void testDebounce();

private:
    QList<KRunner::QueryMatch> launchQuery(const QString& query);

    QTemporaryDir m_root;
    QString m_runsFile;
    std::unique_ptr<KRunner::RunnerManager> m_manager;
};

void IpcRunnerTest::initTestCase()
{
    QVERIFY(m_root.isValid());
    const QString runtime = m_root.filePath(QStringLiteral("runtime"));
    QVERIFY(QDir().mkpath(runtime));
    QVERIFY(QFile::setPermissions(runtime, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtime));
    qputenv("XDG_DATA_HOME", QFile::encodeName(m_root.filePath(QStringLiteral("data"))));
    qputenv("XDG_DATA_DIRS", QFile::encodeName(m_root.filePath(QStringLiteral("nodata"))));

    m_runsFile = m_root.filePath(QStringLiteral("runs"));
    const QString services = m_root.filePath(QStringLiteral("data/sonic-ipc/services"));
    QVERIFY(QDir().mkpath(services));
    QFile service(services + QStringLiteral("/org.sonicde.test.ipcrunner.service"));
    QVERIFY(service.open(QIODevice::WriteOnly));
    service.write(QStringLiteral("[Service]\nExec=%1 %2\n").arg(QStringLiteral(TEST_IPC_RUNNER), m_runsFile).toUtf8());
    service.close();

    const QString plugins = m_root.filePath(QStringLiteral("data/krunner/ipcplugins"));
    QVERIFY(QDir().mkpath(plugins));
    QFile metadata(plugins + QStringLiteral("/ipcrunnertest.desktop"));
    QVERIFY(metadata.open(QIODevice::WriteOnly));
    metadata.write(
        "[Desktop Entry]\nName=IPC runner test\nType=Service\nX-KDE-PluginInfo-Name=ipcrunnertest\nX-KDE-PluginInfo-EnabledByDefault=true\n"
        "X-Plasma-API=SonicIpc\nX-Sonic-Ipc-Service=org.sonicde.test.ipcrunner\nX-Plasma-Runner-Unique-Results=true\n");
    metadata.close();
    QFile debounced(plugins + QStringLiteral("/ipcrunnertest-debounced.desktop"));
    QVERIFY(debounced.open(QIODevice::WriteOnly));
    debounced.write(
        "[Desktop Entry]\nName=Debounced IPC runner test\nType=Service\nX-KDE-PluginInfo-Name=ipcrunnertest-debounced\n"
        "X-KDE-PluginInfo-EnabledByDefault=true\nX-Plasma-API=SonicIpc\nX-Sonic-Ipc-Service=org.sonicde.test.ipcrunner\n"
        "X-Sonic-Runner-Debounce-Ms=400\n");
    debounced.close();

    m_manager = std::make_unique<KRunner::RunnerManager>();
    const auto runners = m_manager->runners();
    // The manager finds the runner in krunner/ipcplugins like any installed runner.
    QVERIFY(std::any_of(runners.cbegin(), runners.cend(), [](KRunner::AbstractRunner* runner) {
        return runner->id() == QLatin1String("ipcrunnertest");
    }));
}

void IpcRunnerTest::cleanupTestCase()
{
    m_manager->matchSessionComplete();
    QTRY_VERIFY_WITH_TIMEOUT(!Sonic::Ipc::Service::isRunning(QStringLiteral("org.sonicde.test.ipcrunner")), 5000);
    m_manager.reset();
}

QList<KRunner::QueryMatch> IpcRunnerTest::launchQuery(const QString& query)
{
    // The manager ignores a query identical to the previous one, so each starts from a reset.
    m_manager->reset();
    QSignalSpy finished(m_manager.get(), &KRunner::RunnerManager::queryFinished);
    m_manager->launchQuery(query, QStringLiteral("ipcrunnertest"));
    if (!finished.wait(10000)) {
        return {};
    }
    return m_manager->matches();
}

void IpcRunnerTest::testMatch()
{
    const QList<KRunner::QueryMatch> matches = launchQuery(QStringLiteral("foo"));
    QCOMPARE(matches.size(), 2);
    const KRunner::QueryMatch& first = matches.at(0);
    QCOMPARE(first.text(), QStringLiteral("Foo one"));
    QCOMPARE(first.subtext(), QStringLiteral("~/folder"));
    QCOMPARE(first.iconName(), QStringLiteral("document"));
    QCOMPARE(first.matchCategory(), QStringLiteral("Files"));
    QCOMPARE(first.urls(), QList<QUrl>{QUrl::fromLocalFile(QStringLiteral("/tmp/foo-one"))});
    QCOMPARE(matches.at(1).text(), QStringLiteral("Foo two"));

    QVERIFY(launchQuery(QStringLiteral("bar")).isEmpty());
}

void IpcRunnerTest::testActions()
{
    const QList<KRunner::QueryMatch> matches = launchQuery(QStringLiteral("foo"));
    QCOMPARE(matches.size(), 2);
    QCOMPARE(matches.at(0).actions().size(), 2);
    QCOMPARE(matches.at(1).actions().size(), 1);
    QCOMPARE(matches.at(1).actions().constFirst().id(), QStringLiteral("open-folder"));
}

void IpcRunnerTest::testRun()
{
    const QList<KRunner::QueryMatch> matches = launchQuery(QStringLiteral("foo"));
    QCOMPARE(matches.size(), 2);
    const KRunner::QueryMatch& second = matches.at(1);
    m_manager->run(second, second.actions().constFirst());
    QTRY_VERIFY(QFile::exists(m_runsFile));
    QFile runs(m_runsFile);
    QVERIFY(runs.open(QIODevice::ReadOnly));
    QCOMPARE(runs.readAll(), QByteArray("second|open-folder\n"));
}

void IpcRunnerTest::testDebounce()
{
    const QString queriesFile = m_runsFile + QStringLiteral(".queries");
    QFile::remove(queriesFile);
    m_manager->reset();
    QElapsedTimer timer;
    timer.start();
    // Typed in quick succession: only the last query, after the pause, reaches the runner program.
    m_manager->launchQuery(QStringLiteral("f"), QStringLiteral("ipcrunnertest-debounced"));
    m_manager->launchQuery(QStringLiteral("fo"), QStringLiteral("ipcrunnertest-debounced"));
    m_manager->launchQuery(QStringLiteral("foo"), QStringLiteral("ipcrunnertest-debounced"));
    QTRY_COMPARE_WITH_TIMEOUT(m_manager->matches().size(), 2, 10000);
    QVERIFY(timer.elapsed() >= 400);
    QFile queries(queriesFile);
    QVERIFY(queries.open(QIODevice::ReadOnly));
    QCOMPARE(queries.readAll(), QByteArray("foo\n"));
}

QTEST_MAIN(IpcRunnerTest)

#include "ipcrunnertest.moc"

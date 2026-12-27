#include "AudioFeed.hpp"
#include "ChatTranscriptModel.hpp"
#include "TranscriptWindow.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QTimer>
#include <QWebSocket>
#include <cstdio>
#include <string_view>

int main(int argc, char** argv) {
    // Select the platform before constructing QApplication. The check runs
    // the same widgets and event loop without displaying a desktop window.
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--check") {
            qputenv("QT_QPA_PLATFORM", "offscreen");
#ifdef Q_OS_WIN
            // Qt's offscreen plugin does not discover the Windows font store.
            // Use installed fonts locally without shipping a font file.
            const auto root = qEnvironmentVariable("SystemRoot");
            if (!root.isEmpty()) {
                const auto fonts = QDir(root).filePath("Fonts");
                qputenv("QT_QPA_FONTDIR", QFile::encodeName(fonts));
            }
#endif
        }
    }
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QCommandLineParser cli;
    cli.setApplicationDescription("FluentBridge local transcript client. Start with python run.py.");
    cli.addHelpOption();
    cli.addOptions({
        {"ws-port", "Loopback WebSocket port.", "port"},
        {"mic-port", "Loopback Microphone UDP port.", "port"},
        {"system-port", "Loopback System UDP port.", "port"},
        {{"mic-wav", "mic"}, "Synthetic Microphone fixture.", "file"},
        {{"system-wav", "system"}, "Synthetic System fixture.", "file"},
        {"check", "Validate both visible transcript rows offscreen and exit."},
        {"screenshot", "Save the finished window as a new PNG.", "file"}
    });
    cli.process(app);
    const auto wsPort = cli.value("ws-port").toUShort();
    const auto micPort = cli.value("mic-port").toUShort();
    const auto systemPort = cli.value("system-port").toUShort();
    if (!wsPort || !micPort || !systemPort || micPort == systemPort) {
        std::fputs("Expected valid ports and distinct UDP destinations.\n", stderr);
        return 2;
    }
    AudioFeed mic(micPort), system(systemPort);
    if (!mic.load(cli.value("mic-wav")) || !system.load(cli.value("system-wav"))) {
        std::fputs("Expected two short 16 kHz mono PCM16 WAV fixtures.\n", stderr);
        return 2;
    }

    TranscriptWindow window;
    ChatTranscriptModel transcript;
    QTimer cadence, deadline;
    QHash<QString, int> openRows;
    QSet<QString> finals;
    bool finished = false;
    QWebSocket socket;
    socket.setProxy(QNetworkProxy::NoProxy);
    socket.setMaxAllowedIncomingMessageSize(16384);
    auto fail = [&](const QString& reason) {
        if (finished) return;
        finished = true;
        cadence.stop();
        std::fprintf(stderr, "%s\n", reason.toUtf8().constData());
        app.exit(1);
    };

    // The backend binds both UDP listeners before accepting our connection.
    // Pace each source independently, even if one fixture finishes earlier.
    cadence.setTimerType(Qt::PreciseTimer);
    QObject::connect(&cadence, &QTimer::timeout, &app, [&] {
        if (!mic.sendNext() || !system.sendNext()) return fail("Loopback UDP write failed.");
        if (mic.finished() && system.finished()) {
            cadence.stop();
            window.setStatus("Finishing translation…");
        }
    });
    QObject::connect(&socket, &QWebSocket::connected, &app, [&] {
        window.setStatus("Streaming sample audio…");
        cadence.start(32);
    });
    QObject::connect(&socket, &QWebSocket::errorOccurred, &app, [&](auto) {
        fail("WebSocket error: " + socket.errorString());
    });
    QObject::connect(&socket, &QWebSocket::disconnected, &app, [&] {
        fail("WebSocket closed before both translations finished.");
    });
    QObject::connect(&deadline, &QTimer::timeout, &app, [&] {
        fail("Timed out waiting for both translations.");
    });

    // Dispatch incoming translation events through the Qt model. This sample
    // has exactly one utterance per source, so no row may follow a final.
    QObject::connect(&socket, &QWebSocket::textMessageReceived, &app, [&](const QString& json) {
        if (finished) return;
        const auto event = QJsonDocument::fromJson(json.toUtf8()).object();
        if (event["type"] != "translation") return;
        const auto source = event["source"].toString();
        const auto original = event["original"].toString();
        const auto translation = event["translation"].toString();
        const bool final = event["is_final"].toBool();
        if ((source != "Microphone" && source != "System") || finals.contains(source)
            || !event["is_final"].isBool() || original.trimmed().isEmpty()
            || !event["translation"].isString() || (final && translation.trimmed().isEmpty())) {
            return fail("Invalid translation event.");
        }
        const int row = transcript.addOrUpdateMessage({source, original, translation, final});
        if (!final && !openRows.contains(source)) openRows.insert(source, row);
        if (openRows.value(source, -1) != row) return fail("Expected an interim row before final.");
        const auto snapshot = transcript.snapshot(row);
        window.display(snapshot);
        if (!window.matches(snapshot)) return fail("Visible transcript differs from the model.");
        const auto line = QJsonDocument(snapshot).toJson(QJsonDocument::Compact);
        std::puts(line.constData());
        std::fflush(stdout);
        if (final) finals.insert(source);
        if (finals.size() != 2) return;
        if (transcript.rowCount() != 2 || !mic.finished() || !system.finished())
            return fail("Unexpected transcript size or incomplete audio transfer.");

        // Verify both source panels together after the last repaint.
        window.setStatus("Both translations complete");
        window.repaint();
        if (!window.hasReadableText()) return fail("Missing display glyphs. Check system fonts.");
        for (int i = 0; i < transcript.rowCount(); ++i) {
            if (!window.matches(transcript.snapshot(i))) return fail("Final row mismatch.");
        }
        if (cli.isSet("screenshot")) {
            QFile png(cli.value("screenshot"));
            if (!png.open(QIODevice::WriteOnly | QIODevice::NewOnly)
                || !window.grab().save(&png, "PNG")) return fail("Cannot create screenshot.");
        }
        finished = true;
        deadline.stop();
        if (cli.isSet("check")) app.exit(0);
    });

    window.show();
    deadline.start(60000);
    socket.open(QUrl(QString("ws://127.0.0.1:%1").arg(wsPort)));
    const int result = app.exec();
    // Prevent late disconnect handlers from accessing destroyed UI state.
    QObject::disconnect(&socket, nullptr, &app, nullptr);
    socket.close();
    return result;
}

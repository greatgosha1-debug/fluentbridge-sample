#pragma once

#include <QUdpSocket>

// One feed per source, each with its own port and sequence counter.
class AudioFeed {
public:
    explicit AudioFeed(quint16 port) : port_(port) {}
    bool load(const QString& path);
    bool sendNext();
    bool finished() const { return finished_; }

private:
    QUdpSocket socket_;
    quint16 port_;
    QByteArray pcm_;
    qsizetype offset_ = 0;
    quint32 sequence_ = 0;
    bool finished_ = false;
};

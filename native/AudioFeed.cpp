#include "AudioFeed.hpp"
#include "udp_packet.hpp"

#include <QDateTime>
#include <QFile>
#include <QtEndian>
#include <algorithm>
#include <bit>
#include <cstring>

bool AudioFeed::load(const QString& path) {
    // Only accept short, uncompressed, mono 16 kHz fixtures. Allow extra
    // RIFF chunks such as the metadata produced by speech synthesizers.
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024) return false;
    const auto bytes = file.readAll();
    if (!bytes.startsWith("RIFF") || bytes.mid(8, 4) != "WAVE") return false;
    bool validFormat = false;
    for (qsizetype pos = 12; pos + 8 <= bytes.size();) {
        const auto id = bytes.mid(pos, 4);
        const qsizetype size = qFromLittleEndian<quint32>(bytes.constData() + pos + 4);
        pos += 8;
        if (size > bytes.size() - pos) return false;
        if (id == "fmt " && size >= 16) {
            const auto* fmt = bytes.constData() + pos;
            validFormat = qFromLittleEndian<quint16>(fmt) == 1 &&
                          qFromLittleEndian<quint16>(fmt + 2) == 1 &&
                          qFromLittleEndian<quint32>(fmt + 4) == 16000 &&
                          qFromLittleEndian<quint16>(fmt + 12) == 2 &&
                          qFromLittleEndian<quint16>(fmt + 14) == 16;
        } else if (id == "data") {
            if (!validFormat || !size || size % 2) return false;
            pcm_ = bytes.mid(pos, size);
            return true;
        }
        pos += size + size % 2;
    }
    return false;
}

bool AudioFeed::sendNext() {
    if (finished_) return true;
    static_assert(std::endian::native == std::endian::little);
    // Preserve the fixed-size FluentBridge wire packet. Zero-initialization
    // pads the last partial frame. One empty packet ends this fixture.
    network_protocol::AudioFramePacket packet{};
    packet.sequence_number = sequence_++;
    packet.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
    packet.payload_size = static_cast<quint16>(
        std::min<qsizetype>(pcm_.size() - offset_, packet.audio_data.size()));
    std::memcpy(packet.audio_data.data(), pcm_.constData() + offset_, packet.payload_size);
    offset_ += packet.payload_size;
    finished_ = packet.payload_size == 0;
    return socket_.writeDatagram(reinterpret_cast<const char*>(&packet),
                                 sizeof(packet), QHostAddress::LocalHost, port_) == sizeof(packet);
}

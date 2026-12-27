#pragma once

#include <cstdint>
#include <array>

namespace network_protocol {

    // Prevent compiler from adding padding bytes for memory alignment
    #pragma pack(push, 1)

    // Represents a single frame of audio transmitted over UDP
    struct AudioFramePacket {
        // Incrementing ID to detect out-of-order or dropped UDP packets
        uint32_t sequence_number;

        // Epoch timestamp in milliseconds for UI synchronization
        uint64_t timestamp_ms;

        // The number of valid audio bytes in the payload array
        uint16_t payload_size;

        // 32 ms of mono PCM at 16 kHz, 16 bits per sample.
        std::array<uint8_t, 1024> audio_data;
    };

    // Restore default compiler padding behavior
    #pragma pack(pop)

    static_assert(sizeof(AudioFramePacket) == 1038);
} // namespace network_protocol

#include "comm/RaceTraceArchive.h"

#ifdef LFR_ESP32S3
#include <algorithm>
#include <cstring>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <esp_spi_flash.h>

namespace {
constexpr uint32_t ARCHIVE_MAGIC = 0x4C465231;  // LFR1
constexpr uint32_t SECTOR = 4096;
struct Header {
    uint32_t magic;
    uint32_t count;
    uint32_t dropped;
    uint32_t frameBytes;
    uint32_t crc;
};

const esp_partition_t* findTracePartition() {
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        static_cast<esp_partition_subtype_t>(0x40), "race_trace");
}
}

bool archiveRaceTrace(const RaceTrace& trace) {
    const esp_partition_t* part = findTracePartition();
    const auto* frames = reinterpret_cast<const uint8_t*>(trace.data());
    const uint32_t count = trace.count();
    if (!part || !frames || !count || count > (part->size - sizeof(Header)) / sizeof(RaceTraceFrame)) {
        return false;
    }
    const uint32_t size = count * sizeof(RaceTraceFrame);
    const Header header{ARCHIVE_MAGIC, count, trace.dropped(), sizeof(RaceTraceFrame),
                        esp_rom_crc32_le(0, frames, size)};
    const uint32_t sectors = (sizeof(header) + size + SECTOR - 1) / SECTOR;
    if (esp_partition_erase_range(part, 0, sectors * SECTOR) != ESP_OK) return false;

    // A RAM interna fica disponível durante a escrita, mesmo com o cache externo suspenso.
    uint8_t chunk[1024];
    for (uint32_t offset = 0; offset < size; offset += sizeof chunk) {
        const uint32_t length = std::min<uint32_t>(size - offset, sizeof chunk);
        std::memcpy(chunk, frames + offset, length);
        if (esp_partition_write(part, sizeof(header) + offset, chunk, length) != ESP_OK) {
            return false;
        }
    }
    return esp_partition_write(part, 0, &header, sizeof(header)) == ESP_OK;
}

bool readRaceTraceArchive(void (*receive)(const RaceTraceFrame*, uint32_t, uint32_t)) {
    const auto* part = findTracePartition();
    Header header{};
    if (!part || !receive || esp_partition_read(part, 0, &header, sizeof(header)) != ESP_OK ||
        header.magic != ARCHIVE_MAGIC || header.frameBytes != sizeof(RaceTraceFrame) ||
        header.count == 0 || header.count > (part->size - sizeof(header)) / sizeof(RaceTraceFrame)) {
        return false;
    }
    const uint32_t size = header.count * sizeof(RaceTraceFrame);
    const void* mapped = nullptr;
    spi_flash_mmap_handle_t handle;
    if (esp_partition_mmap(part, sizeof(header), size, SPI_FLASH_MMAP_DATA,
                           &mapped, &handle) != ESP_OK) return false;
    const auto* frames = static_cast<const RaceTraceFrame*>(mapped);
    const bool valid = esp_rom_crc32_le(0, static_cast<const uint8_t*>(mapped), size) == header.crc;
    if (valid) receive(frames, header.count, header.dropped);
    spi_flash_munmap(handle);
    return valid;
}
#endif

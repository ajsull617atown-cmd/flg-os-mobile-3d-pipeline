#pragma once
#include <cstdint>

namespace flg {

constexpr uint32_t kFormatSchemaVersion = 1;
constexpr uint32_t kFlashPageBytes      = 4096;
constexpr uint32_t kMicroChunkOutBytes  = 256 * 1024; // 256 KB uncompressed slot
constexpr uint32_t kRingBufferSlots     = 2160;       // 540 MB total ring buffer
constexpr uint32_t kVerticesPerMeshlet  = 16384;      // 16384 * 16B = 256 KB
constexpr uint32_t kAstcBlocksPerTile   = 16384;      // 512x512 ASTC 4x4 = 256 KB

// 16-byte GPU-native packed vertex (matches spen_extrude.comp & bit_unpack.comp)
struct alignas(16) PackedVertex {
    uint16_t posX;
    uint16_t posY;
    uint16_t posZ;
    uint16_t octNormal;
    uint32_t uvMaterial;
    uint32_t tangentAO;
};
static_assert(sizeof(PackedVertex) == 16, "PackedVertex must be 16 bytes");

// 16-byte GPU-native ASTC 4x4 block
struct alignas(16) Astc4x4Block {
    uint32_t words[4];
};
static_assert(sizeof(Astc4x4Block) == 16, "Astc4x4Block must be 16 bytes");

// 64-byte header at the start of every 4 KB page-aligned record in vault_80x.bin
struct alignas(64) VaultChunkHeader {
    uint32_t magic;             // 0x464C4738 ("FLG8")
    uint16_t schemaVersion;     // kFormatSchemaVersion
    uint16_t beltDomain;        // 1=Meshlet, 2=ASTC, 3=Physics, 4=Culling, 5=Shader
    uint64_t chunkHash;         // xxHash64 key
    uint32_t compressedBytes;   // Payload byte length (e.g., 3200 bytes)
    uint32_t uncompressedBytes; // Target output size (262144 bytes)
    uint32_t checksum32;        // Fast payload integrity check
    uint8_t  reserved[36];
};
static_assert(sizeof(VaultChunkHeader) == 64, "VaultChunkHeader must be 64 bytes");

} // namespace flg

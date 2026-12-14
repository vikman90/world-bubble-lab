# Chunk Binary & World Metadata Specification

Persisted worlds are stored inside a target directory (default `world_data/`) consisting of one JSON metadata manifest and per-chunk binary files:

```text
world_data/
├── world_meta.json
└── chunks/
    ├── chunk_78_78.bin
    ├── chunk_78_79.bin
    └── ...
```

---

## `world_meta.json` Schema

Written and parsed by `ChunkSerializer::saveWorldMeta` and `ChunkSerializer::loadWorldMeta`:

```json
{
  "formatVersion": 1,
  "createdUtc": "2026-12-14T00:00:00Z",
  "savedChunksCount": 121,
  "worldConfig": {
    "worldSeed": 1337,
    "worldSizeMeters": 10000.0,
    "chunkSizeMeters": 64.0,
    "gridChunksX": 157,
    "gridChunksZ": 157,
    "heightmapResolution": 17,
    "minElevation": -12.0,
    "maxElevation": 96.0
  }
}
```

---

## `chunks/chunk_<X>_<Z>.bin` Binary Layout

All multi-byte integers and IEEE-754 single-precision floats are encoded explicitly in **little-endian** byte order (`ChunkSerializer.cpp`).

### Header (`48` bytes fixed)

| Offset | Size (bytes) | Type | Field | Description |
|---:|---:|---|---|---|
| `0` | `4` | `char[4]` | `magic` | Fixed ASCII signature `'W','B','C','K'` |
| `4` | `4` | `uint32_t` | `formatVersion` | Currently `1` |
| `8` | `4` | `int32_t` | `coord.x` | Chunk X grid index (`0..156`) |
| `12` | `4` | `int32_t` | `coord.z` | Chunk Z grid index (`0..156`) |
| `16` | `4` | `uint32_t` | `chunkSeed` | Deterministic 32-bit seed derived from `(worldSeed, x, z)` |
| `20` | `2` | `uint16_t` | `resolution` | Heightmap grid samples per axis (default `17`) |
| `22` | `1` | `uint8_t` | `dominantBiome` | `BiomeType` enum (`0=Water`, `1=Plains`, `2=Forest`, `3=Hills`, `4=Mountains`, `5=Desert`) |
| `23` | `1` | `uint8_t` | `reserved` | Padding byte (`0`) |
| `24` | `4` | `float` | `chunkSizeMeters` | Physical chunk width/depth in meters (default `64.0`) |
| `28` | `4` | `float` | `minHeight` | Minimum vertex height in chunk (meters) |
| `32` | `4` | `float` | `maxHeight` | Maximum vertex height in chunk (meters) |
| `36` | `4` | `uint32_t` | `heightCount` | Must equal `resolution * resolution` (default `289`) |
| `40` | `4` | `uint32_t` | `propCount` | Number of `PropInstance` records following biomes |
| `44` | `4` | `uint32_t` | `payloadChecksum` | 32-bit FNV-1a hash over all payload bytes (`[48 .. EOF)`) |

### Payload (`[48 .. EOF)`)

1. **Heightmap array** (`heightCount * 4` bytes):
   - Row-major (`iz * resolution + ix`) `float` elevations in meters.
2. **Biome array** (`heightCount * 1` byte):
   - Row-major `uint8_t` `BiomeType` value per vertex sample.
3. **Prop instances array** (`propCount * 28` bytes):

Each `PropInstance` record is **28 bytes**:

| Relative Offset | Size (bytes) | Type | Field | Description |
|---:|---:|---|---|---|
| `0` | `2` | `uint16_t` | `type` | `0 = Building`, `1 = Tree` |
| `2` | `2` | `uint16_t` | `reserved` | Padding (`0`) |
| `4` | `4` | `float` | `position.x` | World-space X coordinate (meters) |
| `8` | `4` | `float` | `position.y` | World-space Y elevation (meters) |
| `12` | `4` | `float` | `position.z` | World-space Z coordinate (meters) |
| `16` | `4` | `float` | `yawRadians` | Rotation around world +Y axis |
| `20` | `4` | `float` | `scale` | Uniform model scale factor |
| `24` | `4` | `uint32_t` | `seed` | Deterministic prop variation seed |

### Integrity Verification

`ChunkSerializer::loadChunk` validates:
1. File length $\ge 48$ bytes and exact match to `48 + heightCount * 5 + propCount * 28`.
2. Magic bytes equal `WBCK` and `formatVersion == 1`.
3. `resolution >= 2` and `heightCount == resolution * resolution`.
4. 32-bit FNV-1a checksum (`offset_basis = 2166136261`, `prime = 16777619`) over the entire payload matches `payloadChecksum`.

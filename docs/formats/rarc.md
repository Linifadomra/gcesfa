# RARC Format Specification

Data model and reader/writer for the Nintendo RARC (.arc) archive format.
Uses mmap and std::span for zero-copy file entry access.

## References

- [http://wiki.tockdom.com/wiki/RARC_(File_Format)](http://wiki.tockdom.com/wiki/RARC_(File_Format))
- JSystem JKRArchive / JKRMemArchive specification

## Structure Specifications

### `RarcNode` (0x10 bytes)

RARC Directory Node Header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `type` | Four-character code folder type ('ROOT', 'TIMG', 'BMD ') |
| 0x04 | `u32` | `nameOffset` | Offset into string table |
| 0x08 | `u16` | `nameHash` | Directory name hash |
| 0x0A | `u16` | `numEntries` | Number of file entries in this directory |
| 0x0C | `u32` | `firstFileIndex` | Index into file entries array |
| - | `string` | `name` | Resolved directory name string |

---

### `RarcFileEntry` (0x14 bytes)

RARC File Entry Header (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `fileId` | Resource file ID (0xFFFF for subdirectories) |
| 0x02 | `u16` | `nameHash` | File name hash |
| 0x04 | `u8` | `typeFlags` | Entry type flags: 0x01 = file, 0x02 = directory, 0x04 = compressed, 0x11 = standard file |
| 0x05 | `u32` | `nameOffset` | 24-bit offset into string table |
| 0x09 | `u32` | `dataOffset` | Offset into file data block (or directory node index if directory) |
| 0x0D | `u32` | `dataSize` | File data size in bytes (or node size if directory) |
| 0x11 | `u32` | `reserved` | Reserved alignment field (0) |
| - | `string` | `name` | Resolved file or directory name string |
| 0x15 | `std::span<const uint8_t>` | `data` | File binary payload span (view into mapped memory or ownedBuffer) |
| - | `vector<u8>` | `ownedBuffer` | Owning storage when payload is modified / decompressed |

---

### `U8Node` (0xC bytes)

U8 Archive Node Header (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `type` | Node type (0x00 = file, 0x01 = directory) |
| 0x01 | `u32` | `nameOffset` | 24-bit offset into string table |
| 0x05 | `u32` | `dataOffset` | File: absolute offset to data; Directory: parent directory index |
| 0x09 | `u32` | `size` | File: data size; Directory: next node index (or total nodes for root) |
| - | `string` | `name` | Resolved node name string |
| 0x0D | `std::span<const uint8_t>` | `data` | File payload span (view into mapped memory or ownedBuffer) |
| - | `vector<u8>` | `ownedBuffer` | Owning storage when payload is modified / decompressed |

---

### `RarcArchive` (0x65 bytes)

Top-Level Asset Representation for .arc and .szs (RARC / U8) archive files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `bool` | `isU8` | True if loaded from U8 archive format |
| 0x01 | `std::shared_ptr<void>` | `mappedMemoryHolder` | Keeps mmap / backing resources alive |
| - | `vector<u8>` | `backingStorage` | Decompressed root or in-memory backing storage |
| 0x05 | `u32` | `u8RootNodeOffset` | U8 root node offset |
| 0x09 | `u32` | `u8HeaderSize` | U8 header size in bytes |
| 0x0D | `u32` | `u8DataOffset` | U8 data offset |
| 0x11 | `u8[16]` | `u8Reserved` | U8 reserved header padding (16 bytes) |
| - | `vector<U8Node>` | `u8Nodes` | U8 archive hierarchy nodes |
| 0x21 | `u32` | `signature` | Magic signature 'RARC' (0x52415243) |
| 0x25 | `u32` | `fileLength` | Total file size in bytes |
| 0x29 | `u32` | `headerLength` | Size of header (0x20 bytes) |
| 0x2D | `u32` | `fileDataOffset` | Offset to file data section |
| 0x31 | `u32` | `fileDataLength` | Length of file data section in bytes |
| 0x35 | `u32` | `mramSize` | Memory RAM buffer size |
| 0x39 | `u32` | `aramSize` | Audio RAM buffer size |
| 0x3D | `u32` | `dvdSize` | DVD disk buffer size |
| 0x41 | `u32` | `numNodes` | Number of directory nodes |
| 0x45 | `u32` | `nodeOffset` | Offset to node directory table |
| 0x49 | `u32` | `numFileEntries` | Number of file entries |
| 0x4D | `u32` | `fileEntryOffset` | Offset to file entry table |
| 0x51 | `u32` | `stringTableLength` | Length of string table in bytes |
| 0x55 | `u32` | `stringTableOffset` | Offset to string table |
| 0x59 | `u16` | `nextFreeFileId` | Next available free file ID |
| 0x5B | `u8` | `syncFileIdsAndIndices` | Synchronize file IDs and indices flag |
| 0x5C | `u8[5]` | `reservedInfo` | Reserved alignment padding (5 bytes) |
| - | `vector<RarcNode>` | `nodes` | Directory nodes |
| - | `vector<RarcFileEntry>` | `fileEntries` | File entries |
| - | `vector<u8>` | `stringTable` | String table byte pool |
| 0x61 | `std::span<const uint8_t>` | `rawPassthrough` | Raw passthrough data payload span |
| - | `vector<u8>` | `ownedRawPassthrough` | Owned copy backing rawPassthrough |

---

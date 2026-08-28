# RARC Format Specification

Data model and reader/writer for the Nintendo RARC (.arc) archive format.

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
| - | `vector<u8>` | `data` | File binary payload |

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
| - | `vector<u8>` | `data` | File payload (if file) |

---

### `RarcArchive` (0x5D bytes)

Top-Level Asset Representation for .arc and .szs (RARC / U8) archive files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `bool` | `isU8` | True if loaded from U8 archive format |
| 0x01 | `u32` | `u8RootNodeOffset` | U8 root node offset |
| 0x05 | `u32` | `u8HeaderSize` | U8 header size in bytes |
| 0x09 | `u32` | `u8DataOffset` | U8 data offset |
| 0x0D | `u8[16]` | `u8Reserved` | U8 reserved header padding (16 bytes) |
| - | `vector<U8Node>` | `u8Nodes` | U8 archive hierarchy nodes |
| 0x1D | `u32` | `signature` | Magic signature 'RARC' (0x52415243) |
| 0x21 | `u32` | `fileLength` | Total file size in bytes |
| 0x25 | `u32` | `headerLength` | Size of header (0x20 bytes) |
| 0x29 | `u32` | `fileDataOffset` | Offset to file data section |
| 0x2D | `u32` | `fileDataLength` | Length of file data section in bytes |
| 0x31 | `u32` | `mramSize` | Memory RAM buffer size |
| 0x35 | `u32` | `aramSize` | Audio RAM buffer size |
| 0x39 | `u32` | `dvdSize` | DVD disk buffer size |
| 0x3D | `u32` | `numNodes` | Number of directory nodes |
| 0x41 | `u32` | `nodeOffset` | Offset to node directory table |
| 0x45 | `u32` | `numFileEntries` | Number of file entries |
| 0x49 | `u32` | `fileEntryOffset` | Offset to file entry table |
| 0x4D | `u32` | `stringTableLength` | Length of string table in bytes |
| 0x51 | `u32` | `stringTableOffset` | Offset to string table |
| 0x55 | `u16` | `nextFreeFileId` | Next available free file ID |
| 0x57 | `u8` | `syncFileIdsAndIndices` | Synchronize file IDs and indices flag |
| 0x58 | `u8[5]` | `reservedInfo` | Reserved alignment padding (5 bytes) |
| - | `vector<RarcNode>` | `nodes` | Directory nodes |
| - | `vector<RarcFileEntry>` | `fileEntries` | File entries |
| - | `vector<u8>` | `stringTable` | String table byte pool |
| - | `vector<u8>` | `rawPassthrough` | Raw passthrough data payload |

---

# BMG Format Specification

Data model and reader/writer for the Nintendo BMG (.bmg) message text format.

## References

- [https://wiki.cloudmodding.com/zgcn/BMG](https://wiki.cloudmodding.com/zgcn/BMG)
- [https://github.com/LagoLunatic/GCFT](https://github.com/LagoLunatic/GCFT)
- JSystem JMessage specification (JMessage, JMSMesgEntry_c, dMsgFlow_c)

## Structure Specifications

### `BmgHeader` (0x20 bytes)

Message File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u64` | `magic` | Magic identifier 'MESGbmg1' (8 bytes) |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `sectionNum` | Number of sections in file |
| 0x10 | `u8` | `encoding` | Text encoding (1 = CP1252, 2 = UTF-16BE, 3 = Shift-JIS, 4 = UTF-8) |
| 0x11 | `u8[15]` | `padding` | Header padding to 0x20 bytes |

---

### `BmgInf1Entry` (0x14 bytes)

Message Info Entry (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `stringOffset` | Byte offset to message string in DAT1/STR1 data section |
| 0x04 | `u16` | `messageId` | Message ID |
| 0x06 | `u16` | `eventLabelId` | Event flow label identifier |
| 0x08 | `u8` | `seSpeaker` | Sound effect speaker ID |
| 0x09 | `u8` | `fukiKind` | Balloon / dialogue window style |
| 0x0A | `u8` | `outputType` | Dialogue output mode |
| 0x0B | `u8` | `fukiPosType` | Dialogue balloon placement position |
| 0x0C | `u8` | `subMsgIndex` | Sub-message or item variant index (0xFF = none) |
| 0x0D | `u8` | `arrange` | Text alignment arrangement (0 = left, 1 = center) |
| 0x0E | `u8` | `seMood` | Sound effect mood / pitch modulation |
| 0x0F | `u8` | `cameraId` | Camera animation ID |
| 0x10 | `u8` | `baseAnmId` | Speaker base animation ID |
| 0x11 | `u8` | `faceAnmId` | Speaker facial animation ID |
| 0x12 | `u16` | `boxLineCount` | Textbox line count limit (high byte: lines 1, 4, 9) |
| 0x14 | `u16` | `unitSingular` | Unit name singular form |
| 0x16 | `u16` | `unitPlural` | Unit name plural form |
| - | `vector<u8>` | `extra` | Extra entry attributes if entrySize > 0x14 |

---

### `BmgInf1Block` (0x10 bytes)

Message Info Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'INF1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `entryNum` | Number of message entries in section |
| 0x0A | `u16` | `entrySize` | Size of each message info entry in bytes (typically 0x14) |
| 0x0C | `u32` | `padding` | Alignment padding |
| - | `vector<BmgInf1Entry>` | `entries` | Message metadata entries |
| - | `vector<u8>` | `extraPadding` | Section padding bytes |

---

### `BmgDat1Block` (0x8 bytes)

Raw Message Data Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'DAT1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Message text string pool payload |

---

### `BmgStr1Block` (0x8 bytes)

Raw Message String Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'STR1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Message text string pool payload |

---

### `BmgMid1Block` (0x10 bytes)

Message ID List Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'MID1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `entryNum` | Number of message ID entries |
| 0x0A | `u8` | `format` | ID entry format |
| 0x0B | `u8` | `padding` | Alignment padding |
| 0x0C | `u32` | `reserved` | Reserved field |
| - | `vector<u32>` | `messageIDs` | List of unique message IDs |
| - | `vector<u8>` | `extraPadding` | Section padding bytes |

---

### `BmgFlowNode` (0x8 bytes)

Dialogue Flow Node (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `type` | Flow node type (1 = message, 2 = branch, 3 = event) |
| 0x01 | `u8` | `field01` | Node flags or action index |
| 0x02 | `u16` | `msgIndex` | Message index in INF1 table |
| 0x04 | `u16` | `nextNodeIndex` | Default next node index in flow graph |
| 0x06 | `u16` | `param` | Flow condition parameter or branch index |

---

### `BmgFlw1Block` (0x10 bytes)

Dialogue Flow Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'FLW1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `nodeNum` | Number of flow nodes in table |
| 0x0A | `u16` | `branchNum` | Number of branch table entries |
| 0x0C | `u32` | `padding` | Alignment padding |
| - | `vector<BmgFlowNode>` | `nodes` | Dialogue flow nodes |
| - | `vector<u16>` | `branches` | Branch target indices |
| - | `vector<u8>` | `extraPadding` | Section padding bytes |

---

### `BmgFli1Entry` (0x8 bytes)

Dialogue Flow Info Entry (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `labelId` | Flow label identifier in the upper 16 bits |
| 0x04 | `u16` | `nodeIndex` | Entry node index into the FLW1 node table |
| 0x06 | `u16` | `padding` | Alignment padding |

---

### `BmgFli1Block` (0x10 bytes)

Dialogue Flow Info Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'FLI1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `entryNum` | Number of entries in table |
| 0x0A | `u8` | `entrySize` | Size of each entry in bytes |
| 0x0B | `u8` | `padding` | Alignment padding |
| 0x0C | `u32` | `reserved` | Reserved field |
| - | `vector<BmgFli1Entry>` | `entries` | Flow label lookup entries |
| - | `vector<u8>` | `data` | Trailing payload not covered by entries |

---

### `BmgGenericBlock` (0x8 bytes)

Generic Message Block Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Raw block payload |

---

### `BmgFile` (0x20 bytes)

Top-Level Asset Representation for .bmg files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmgHeader` | `header` | Message file header (0x20 bytes) |
| - | `vector<BmgBlockItem>` | `blocks` | Message text and metadata sections |

---

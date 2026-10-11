# GST Format Specification

Byte swapper for GST ghost replay files.

## References

- GhostPlayer.cpp (receiveGhostPacket)

## Structure Specifications

### `GstPacketHeader` (0x4 bytes)

Packet header (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `frameIndex` | Frame index |
| 0x01 | `u8` | `size` | Packet size in bytes, used as the stride |
| 0x02 | `u16` | `updateFlags` | Which fields follow |

---

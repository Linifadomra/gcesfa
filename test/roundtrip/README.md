# GCESFA Roundtrip Test

Generic binary roundtrip validator for GCESFA format parsers.

## What It Does

Tests the complete pipeline: **BE → Parse → LE → Parse → BE**

Verifies that a Big Endian file can be:
1. Parsed to internal representation
2. Exported as Little Endian (native)
3. Re-parsed from Little Endian
4. Exported back to Big Endian
5. **Match the original byte-for-byte**

This validates that the parser and serializer:
- Handle endianness correctly
- Preserve all data without corruption
- Maintain internal structure consistency
- Can round-trip without data loss

## Building

```bash
cd build
cmake .. -DGCESFA_BUILD_TESTS=ON
cmake --build . --target roundtrip_test
```

Binary will be in: `build/bin/roundtrip_test`

## Usage

### From File

```bash
./roundtrip_test path/to/file.bmd
./roundtrip_test model.bdl
./roundtrip_test screen.blo
```

### From Stdin (Pipe)

```bash
cat file.arc | ./roundtrip_test
# Or
./roundtrip_test < animation.bck
```

**Note:** When using stdin, you must set the format:
```bash
ROUNDTRIP_FORMAT=bmd ./roundtrip_test < model.bmd
cat screen.blo | ROUNDTRIP_FORMAT=blo ./roundtrip_test
```

### Batch Testing

Test all BMD files in a directory:
```bash
for file in assets/*.bmd; do
    echo "Testing: $file"
    ./roundtrip_test "$file" || echo "FAILED: $file"
done
```

Test all formats:
```bash
for file in assets/*.*; do
    ./roundtrip_test "$file"
done
```

## Output

### Success
```
Roundtrip test for format: bmd
Input size: 45632 bytes

[1/5] Parsing BE → Native... OK
[2/5] Exporting Native → LE... OK (45632 bytes)
[3/5] Parsing LE → Native... OK
[4/5] Exporting Native → BE... OK (45632 bytes)

[5/5] Comparing original vs. final... Done

✓ PASS - Binary roundtrip successful
  File size: 45632 bytes
```

### Failure
```
Roundtrip test for format: blo
Input size: 8192 bytes

[1/5] Parsing BE → Native... OK
[2/5] Exporting Native → LE... OK (8224 bytes)
[3/5] Parsing LE → Native... OK
[4/5] Exporting Native → BE... OK (8224 bytes)

[5/5] Comparing original vs. final... Done

✗ FAIL - Binary mismatch detected

Size:
  Original: 8192 bytes
  Final:    8224 bytes
  Δ Size:   32 bytes

Differences:
  Total bytes differing: 156 / 8192 (1.9%)
  First difference:      0x120 (byte 288)
  Consecutive diff span: 24 bytes

First difference context:

Original:
  00000110: 49 4e 46 31 00 00 00 10 02 00 02 00 ff ff ff ff  |INF1............|
  00000120: 50 41 4e 32 00 00 00 48 00 00 00 01 ff 00 00 00  |PAN2...H........|
                   ^^                ^^
  00000130: 52 6f 6f 74 00 00 00 00 00 00 00 00 00 00 00 00  |Root............|

Final:
  00000110: 49 4e 46 31 00 00 00 10 02 00 02 00 ff ff ff ff  |INF1............|
  00000120: 42 47 4e 31 00 00 00 08 50 41 4e 32 00 00 00 48  |BGN1....PAN2...H|
                   ^^                ^^
  00000130: 00 00 00 01 ff 00 00 00 52 6f 6f 74 00 00 00 00  |........Root....|
```

## Exit Codes

- `0` - Roundtrip successful (binary match)
- `1` - Roundtrip failed (mismatch) or error

Use in scripts:
```bash
if ./roundtrip_test file.bmd; then
    echo "Format is correct"
else
    echo "Format needs fixing"
fi
```

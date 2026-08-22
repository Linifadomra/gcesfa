# `gcesfa` Format Documentation

Welcome to the **gcesfa** binary format documentation.

`gcesfa` is a C++20 library for identifying, inspecting, byte-swapping, and parsing GameCube and Wii asset formats.

## Supported Formats

| Format | Extension | Description | Specification |
|--------|-----------|-------------|---------------|
| **MSM** | `.msm` | MusyX Sound Manager audio container format (Mario Party 4–7, DDR Mario Mix) | [MSM Specification](formats/msm.md) |
| **PDT** | `.pdt` | Streamed ADPCM audio companion format | [PDT Specification](formats/pdt.md) |
| **BTI** | `.bti` | GX binary texture image format | [BTI Specification](formats/bti.md) |
| **BUN** | `.bun` | File bundle / archive format | [BUN Specification](formats/bun.md) |

## Automatic Generation

The format specification tables in this documentation are **automatically extracted** directly from the C++ headers in `include/gcesfa/formats/` using `scripts/gen_format_docs.py`.

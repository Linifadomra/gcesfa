# `gcesfa` Format Documentation

Welcome to the **gcesfa** binary format documentation.

`gcesfa` is a C++20 library for identifying, inspecting, byte-swapping, and parsing GameCube and Wii asset formats.

## Supported Formats

| Format | Extension | Description | Specification |
|--------|-----------|-------------|---------------|
| **AST** | `.ast` | Nintendo STRM / ADP audio stream format | [AST Specification](formats/ast.md) |
| **BAA** | `.baa` | JAudio2 audio archive descriptor format | [BAA Specification](formats/baa.md) |
| **BAS** | `.bas` | JAudio2 sound animation table | [BAS Specification](formats/bas.md) |
| **BCA** | `.bca` | J3D full joint transformation animation | [BCA Specification](formats/bca.md) |
| **BCK** | `.bck` | J3D joint transformation keyframe animation | [BCK Specification](formats/bck.md) |
| **BCT** | `.bct` | Controller sound table for the Wii Remote speaker | [BCT Specification](formats/bct.md) |
| **BFN** | `.bfn` | JSystem binary font resource format | [BFN Specification](formats/bfn.md) |
| **BLK** | `.blk` | J3D cluster keyframe animation | [BLK Specification](formats/blk.md) |
| **BLO** | `.blo` | J2D screen / UI layout format | [BLO Specification](formats/blo.md) |
| **BLS** | `.bls` | J3D cluster shape deformation format | [BLS Specification](formats/bls.md) |
| **BMD** | `.bmd`, `.bdl` | J3D binary model and display list format | [BMD Specification](formats/bmd.md) |
| **BME** | `.bme` | Binary Melody sequence for the RhythmLib | [BME Specification](formats/bme.md) |
| **BMG** | `.bmg` | JSystem text message and flow format | [BMG Specification](formats/bmg.md) |
| **BMS** | `.bms` | JAudio2 binary music sequence | [BMS Specification](formats/bms.md) |
| **BMT** | `.bmt` | RhythmLib chord parameter table (melody table) | [BMT Specification](formats/bmt.md) |
| **BNR** | `.bnr` | GameCube opening banner | [BNR Specification](formats/bnr.md) |
| **BPK** | `.bpk` | J3D material color keyframe animation | [BPK Specification](formats/bpk.md) |
| **BRFNT** | `.brfnt` | NW4R binary bitmap font | [BRFNT Specification](formats/brfnt.md) |
| **BRK** | `.brk` | J3D TEV color register keyframe animation | [BRK Specification](formats/brk.md) |
| **BRS** | `.brs` | Binary Remix Sequence for the NoteFairy | [BRS Specification](formats/brs.md) |
| **BST** | `.bst` | JAudio2 sound table, name table and sequence collection | [BST Specification](formats/bst.md) |
| **BTI** | `.bti` | GX binary texture image format | [BTI Specification](formats/bti.md) |
| **BTK** | `.btk` | J3D texture SRT keyframe animation | [BTK Specification](formats/btk.md) |
| **BTP** | `.btp` | J3D texture pattern keyframe animation | [BTP Specification](formats/btp.md) |
| **BUN** | `.bun`, `.anm` | File bundle / archive format (Pikmin) | [BUN Specification](formats/bun.md) |
| **BVA** | `.bva` | J3D visibility keyframe animation | [BVA Specification](formats/bva.md) |
| **CANM** | `.canm` | Camera animation (CANM / CKAN) | [CANM Specification](formats/canm.md) |
| **CIT** | `.cit` | RhythmLib chord table | [CIT Specification](formats/cit.md) |
| **CSW** | `.csw` | Controller speaker wave bank | [CSW Specification](formats/csw.md) |
| **DZB** | `.dzb` | 3D octree collision mesh format | [DZB Specification](formats/dzb.md) |
| **DZS** | `.dzs`, `.dzr` | Stage / room scene layout and actor placement | [DZS Specification](formats/dzs.md) |
| **GFX2** | `.gtx`, `.gsh` | Wii U GX2 texture and shader container | [GFX2 Specification](formats/gfx2.md) |
| **GMX** | `.gmx` | Wii U GMX2 3D model format | [GMX Specification](formats/gmx.md) |
| **GST** | `.gst` | Race ghost replay data | [GST Specification](formats/gst.md) |
| **IBNK** | `.ibnk` | JAudio2 instrument bank, embedded in a .baa archive | [IBNK Specification](formats/ibnk.md) |
| **JPC** | `.jpc`, `.jpa` | JSystem particle effect container and resource | [JPC Specification](formats/jpc.md) |
| **KCL** | `.kcl` | 3D spatial collision mesh format | [KCL Specification](formats/kcl.md) |
| **MSM** | `.msm` | MusyX Sound Manager audio container format | [MSM Specification](formats/msm.md) |
| **PDT** | `.pdt` | Streamed ADPCM audio companion format | [PDT Specification](formats/pdt.md) |
| **PLC** | `.plc` | Background polygon code table (dBgPlc) | [PLC Specification](formats/plc.md) |
| **RARC** | `.arc`, `.szs` | Resource archive container (RARC and U8) | [RARC Specification](formats/rarc.md) |
| **RLAN** | `.rlan`, `.brlan` | NW4R layout animation | [RLAN Specification](formats/rlan.md) |
| **RLYT** | `.rlyt`, `.brlyt` | NW4R layout | [RLYT Specification](formats/rlyt.md) |
| **STB** | `.stb` | JStudio script bytecode container | [STB Specification](formats/stb.md) |
| **THP** | `.thp` | GameCube / Wii video and ADPCM audio stream | [THP Specification](formats/thp.md) |
| **TMPK** | `.pack` | Wii U TMPK archive container | [TMPK Specification](formats/tmpk.md) |
| **TPL** | `.tpl` | Texture palette library | [TPL Specification](formats/tpl.md) |
| **WSYS** | `.wsys` | JAudio2 wave system, embedded in a .baa archive | [WSYS Specification](formats/wsys.md) |
| **J3D** | *(internal)* | Common J3D model and animation block structures | [J3D Specification](formats/j3d.md) |

## Automatic Generation

The format specification tables in this documentation are **automatically extracted** directly from the C++ headers under `include/gcesfa/formats/` (grouped by domain: `j3d/`, `j2d/`, `audio/`, `archives/`, `scene/`, `jstudio/`, `effects/`) using `scripts/gen_format_docs.py`. Output is flattened into `docs/formats/`. Headers without wire-level structs are skipped.

### Excluding items with `@nodoc`

Add a `@nodoc` marker to omit something from the generated specification without removing it from the code:

- **Whole header** — put `@nodoc` in the leading file documentation block (`/** @nodoc */`).
- **Single `struct` / `class`** — put `@nodoc` in the `///` comment immediately preceding it.
- **Single field** — put `@nodoc` in the field's trailing comment (`uint32_t reserved; ///< @nodoc`).

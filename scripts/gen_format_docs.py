#!/usr/bin/env python3
"""
Generate markdown format specifications from C++ headers in include/gcesfa/formats/.
"""

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple


TYPE_SIZES: Dict[str, int] = {
    "uint8_t": 1,
    "int8_t": 1,
    "char": 1,
    "bool": 1,
    "uint16_t": 2,
    "int16_t": 2,
    "uint32_t": 4,
    "int32_t": 4,
    "float": 4,
    "f32": 4,
    "uint64_t": 8,
    "int64_t": 8,
    "double": 8,
    "f64": 8,
}


@dataclass
class FieldDoc:
    offset: int
    offset_str: str
    type_name: str
    field_name: str
    size: int
    description: str


@dataclass
class StructDoc:
    name: str
    description: str
    size_bytes: Optional[int] = None
    fields: List[FieldDoc] = field(default_factory=list)


@dataclass
class HeaderDoc:
    filename: str
    title: str
    description: str
    references: List[str] = field(default_factory=list)
    structs: List[StructDoc] = field(default_factory=list)


def clean_description(text: str) -> str:
    if not text:
        return ""
    clean = re.sub(r"^[/\*<>\s]+", "", text).strip()
    clean = clean.replace("—", "-").replace("–", "-")
    clean = clean.replace("-->", "to").replace("->", "to")
    clean = clean.replace("e.g.", "for example").replace("i.e.", "specifically")
    clean = re.sub(r",?\s*preserved\s+verbatim", "", clean, flags=re.IGNORECASE)
    clean = re.sub(r",?\s*verbatim", "", clean, flags=re.IGNORECASE)
    return clean.strip()


def parse_type_size(type_str: str, known_structs: Dict[str, int], known_constants: Dict[str, int]) -> Tuple[int, str]:
    clean_type = type_str.strip()

    array_match = re.match(r"std::array\s*<\s*([^,]+)\s*,\s*([A-Za-z0-9_]+)\s*>", clean_type)
    if array_match:
        elem_type = array_match.group(1).strip()
        count_str = array_match.group(2).strip()
        count = known_constants.get(count_str, int(count_str) if count_str.isdigit() else 1)
        elem_size, disp_elem = parse_type_size(elem_type, known_structs, known_constants)
        return elem_size * count, f"{disp_elem}[{count}]"

    raw_array_match = re.search(r"^(.*?)\s*\[\s*([A-Za-z0-9_]+)\s*\]$", clean_type)
    if raw_array_match:
        elem_type = raw_array_match.group(1).strip()
        count_str = raw_array_match.group(2).strip()
        count = known_constants.get(count_str, int(count_str) if count_str.isdigit() else 1)
        elem_size, disp_elem = parse_type_size(elem_type, known_structs, known_constants)
        return elem_size * count, f"{disp_elem}[{count}]"

    vector_match = re.match(r"std::vector\s*<\s*(.+)\s*>", clean_type)
    if vector_match:
        elem_type = vector_match.group(1).strip()
        _, disp_elem = parse_type_size(elem_type, known_structs, known_constants)
        return 0, f"vector<{disp_elem}>"

    if clean_type == "std::string":
        return 0, "string"

    if clean_type in ("size_t", "std::size_t"):
        return 0, "size_t"

    if re.match(r"std::variant\s*<", clean_type):
        return 0, clean_type

    if clean_type in TYPE_SIZES:
        size = TYPE_SIZES[clean_type]
        name_map = {
            "uint8_t": "u8",
            "int8_t": "s8",
            "uint16_t": "u16",
            "int16_t": "s16",
            "uint32_t": "u32",
            "int32_t": "s32",
            "uint64_t": "u64",
            "int64_t": "s64",
            "float": "f32",
            "double": "f64",
        }
        return size, name_map.get(clean_type, clean_type)

    if clean_type in known_structs:
        return known_structs[clean_type], clean_type

    return 4, clean_type


def find_struct_blocks(content: str) -> List[Tuple[str, str, int, str]]:
    results = []
    pattern = re.compile(r"(?:^|\n)\s*(?:struct|class)\s+([A-Za-z0-9_]+)(?:\s*:\s*[^{]+)?\s*\{")

    for match in pattern.finditer(content):
        struct_name = match.group(1)
        open_brace_idx = match.end() - 1

        pre_text = content[:match.start()].rstrip()
        comment_lines = []
        for line in reversed(pre_text.splitlines()):
            line_str = line.strip()
            if line_str.startswith("//"):
                c_text = line_str.lstrip("/").strip()
                comment_lines.insert(0, c_text)
            elif line_str.endswith("*/"):
                c_text = line_str.replace("/*", "").replace("*/", "").replace("*", "").strip()
                comment_lines.insert(0, c_text)
                break
            else:
                break
        preceding_comment = " ".join(comment_lines)

        brace_count = 1
        i = open_brace_idx + 1
        in_string = False
        in_char = False

        while i < len(content) and brace_count > 0:
            ch = content[i]
            if ch == '"' and not in_char:
                in_string = not in_string
            elif ch == "'" and not in_string:
                in_char = not in_char
            elif not in_string and not in_char:
                if ch == '{':
                    brace_count += 1
                elif ch == '}':
                    brace_count -= 1
            i += 1

        if brace_count == 0:
            body = content[open_brace_idx + 1 : i - 1]
            results.append((struct_name, body, match.start(), preceding_comment))

    return results


def parse_header_file(file_path: Path) -> HeaderDoc:
    content = file_path.read_text(encoding="utf-8")

    doc = HeaderDoc(
        filename=file_path.name,
        title=file_path.stem.upper() + " Format Specification",
        description="",
    )

    header_comment = re.search(r"/\*\*(.*?)\*/", content, re.DOTALL)
    if header_comment:
        lines_comm = header_comment.group(1).splitlines()
        desc_lines = []
        in_ref = False
        for line in lines_comm:
            clean = re.sub(r"^\s*\*\s?", "", line).strip()
            if not clean or clean.startswith("@file"):
                continue
            if "References:" in clean or "References" in clean:
                in_ref = True
                continue
            if in_ref:
                if clean.startswith("-"):
                    ref = clean.lstrip("-").strip()
                    if ref:
                        doc.references.append(ref)
                else:
                    if clean:
                        in_ref = False
            if not in_ref:
                if clean.startswith("@warning"):
                    desc_lines.append("**Warning:** " + clean_description(clean[len("@warning"):].strip()))
                else:
                    desc_lines.append(clean_description(clean))
        doc.description = "\n".join(desc_lines).strip()

    known_structs: Dict[str, int] = {}
    known_constants: Dict[str, int] = {}
    for const_match in re.finditer(r"(?:static\s+)?constexpr\s+[^=]+\s+([A-Za-z0-9_]+)\s*=\s*(\d+|0x[0-9a-fA-F]+)\s*;", content):
        c_name = const_match.group(1)
        val_str = const_match.group(2)
        val = int(val_str, 16) if val_str.startswith("0x") else int(val_str)
        known_constants[c_name] = val

    struct_blocks = find_struct_blocks(content)

    for struct_name, body, start_idx, struct_desc in struct_blocks:
        size_match = re.search(r"(?:0x([0-9a-fA-F]+)|\b(\d+)\b)\s*bytes", struct_desc)
        if size_match:
            if size_match.group(1):
                known_structs[struct_name] = int(size_match.group(1), 16)
            elif size_match.group(2):
                known_structs[struct_name] = int(size_match.group(2))

    for struct_name, body, start_idx, struct_desc in struct_blocks:
        size_from_comment = known_structs.get(struct_name)

        struct_doc = StructDoc(name=struct_name, description=clean_description(struct_desc))

        cur_offset = 0
        nested_depth = 0
        field_lines = body.splitlines()

        for line in field_lines:
            clean_l = line.strip()
            if nested_depth > 0:
                nested_depth += clean_l.count("{") - clean_l.count("}")
                continue
            if re.match(r"^(?:struct|class|enum|union)\b", clean_l) and "{" in clean_l:
                nested_depth += clean_l.count("{") - clean_l.count("}")
                continue
            if not clean_l or clean_l.startswith("//") or clean_l.startswith("/*") or clean_l.startswith("public:") or clean_l.startswith("private:"):
                continue
            if clean_l.startswith("static constexpr"):
                continue

            comment = ""
            hidden = False
            if "//" in clean_l:
                clean_l, raw_c = clean_l.split("//", 1)
                hidden = "@nodoc" in raw_c
                comment = clean_description(raw_c)
            elif "/*" in clean_l:
                clean_l, raw_c = clean_l.split("/*", 1)
                hidden = "@nodoc" in raw_c
                comment = clean_description(raw_c.replace("*/", ""))

            decl = clean_l.strip().rstrip(";")
            decl = re.sub(r"\{[^{}]*\}", "", decl).strip()
            if "=" in decl:
                decl = decl.split("=", 1)[0].strip()

            m = re.search(r"^(.*?)\s+([A-Za-z0-9_]+)((?:\[[^\]]+\])+)?$", decl)
            if not m:
                continue

            raw_type = m.group(1).strip()
            field_name = m.group(2).strip()
            arr_dim = m.group(3)

            if "(" in decl or ")" in decl:
                continue

            if field_name in ("public", "private", "protected", "struct", "class", "enum"):
                continue
            if not raw_type:
                continue

            if arr_dim:
                raw_type = f"{raw_type}{arr_dim}"

            f_size, disp_type = parse_type_size(raw_type, known_structs, known_constants)

            offset_str = f"0x{cur_offset:02X}" if f_size > 0 else "-"
            if not hidden:
                struct_doc.fields.append(
                    FieldDoc(
                        offset=cur_offset,
                        offset_str=offset_str,
                        type_name=disp_type,
                        field_name=field_name,
                        size=f_size,
                        description=comment,
                    )
                )
                if f_size > 0:
                    cur_offset += f_size

        if "@nodoc" in struct_desc:
            continue

        struct_doc.size_bytes = size_from_comment if size_from_comment else cur_offset
        known_structs[struct_name] = struct_doc.size_bytes
        doc.structs.append(struct_doc)

    return doc


def generate_markdown(doc: HeaderDoc) -> str:
    md = []
    md.append(f"# {doc.title}\n")
    if doc.description:
        md.append(f"{doc.description}\n")

    if doc.references:
        md.append("## References\n")
        for ref in doc.references:
            if ref.startswith("http"):
                md.append(f"- [{ref}]({ref})")
            else:
                md.append(f"- {ref}")
        md.append("")

    md.append("## Structure Specifications\n")

    for s in doc.structs:
        if not s.fields:
            continue

        size_text = f" (0x{s.size_bytes:X} bytes)" if s.size_bytes and s.size_bytes > 0 else ""
        md.append(f"### `{s.name}`{size_text}\n")
        if s.description:
            md.append(f"{s.description}\n")

        md.append("| Offset | Type | Name | Description |")
        md.append("|--------|------|------|-------------|")
        for f in s.fields:
            desc = f.description if f.description else "-"
            desc = desc.replace("|", "\\|")
            md.append(f"| {f.offset_str} | `{f.type_name}` | `{f.field_name}` | {desc} |")
        md.append("\n---\n")

    return "\n".join(md)


def has_documented_structs(doc: HeaderDoc) -> bool:
    return any(s.fields for s in doc.structs)


def should_skip_header(content: str, file_path: Path) -> bool:
    if file_path.name == "formats.hpp":
        return True
    header_comment = re.search(r"/\*\*(.*?)\*/", content, re.DOTALL)
    if header_comment and "@nodoc" in header_comment.group(1):
        return True
    return False


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate format documentation from C++ headers.")
    parser.add_argument(
        "--include-dir",
        type=Path,
        default=Path("include/gcesfa/formats"),
        help="Directory containing format .hpp files",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("docs/formats"),
        help="Output directory for generated markdown files",
    )
    args = parser.parse_args()

    if not args.include_dir.is_dir():
        print(f"Error: include directory '{args.include_dir}' not found.", file=sys.stderr)
        return 1

    args.out_dir.mkdir(parents=True, exist_ok=True)

    hpp_files = sorted(p for p in args.include_dir.rglob("*.hpp") if p.is_file())
    if not hpp_files:
        print(f"No .hpp files found in '{args.include_dir}'", file=sys.stderr)
        return 1

    written: set[str] = set()
    for hpp in hpp_files:
        content = hpp.read_text(encoding="utf-8")
        if should_skip_header(content, hpp):
            print(f"Skipped {hpp} (@nodoc or aggregator)")
            continue

        doc = parse_header_file(hpp)
        if not has_documented_structs(doc):
            stale = args.out_dir / f"{hpp.stem}.md"
            if stale.exists():
                stale.unlink()
                print(f"Removed empty doc {stale}")
            else:
                print(f"Skipped {hpp} (no documented structs)")
            continue

        md_content = generate_markdown(doc)
        out_file = args.out_dir / f"{hpp.stem}.md"
        out_file.write_text(md_content, encoding="utf-8")
        written.add(out_file.name)
        print(f"Wrote {out_file} ({len(doc.structs)} structs)")

    for existing in args.out_dir.glob("*.md"):
        if existing.name not in written:
            existing.unlink()
            print(f"Removed stale doc {existing}")

    return 0


if __name__ == "__main__":
    sys.exit(main())

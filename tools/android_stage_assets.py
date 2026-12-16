#!/usr/bin/env python3
"""Stage Arcade Lines assets into android/app/src/main/assets and write asset_manifest.txt."""

import argparse
import hashlib
import os
import shutil
from pathlib import Path


def collect_files(repo_root: Path, packs: list[str]) -> list[tuple[Path, str]]:
    items: list[tuple[Path, str]] = []
    subdirs = ["fonts"] + packs
    for sub in subdirs:
        src_dir = repo_root / "assets" / sub
        if not src_dir.is_dir():
            raise SystemExit(f"Missing asset directory: {src_dir}")
        for path in sorted(src_dir.rglob("*")):
            if path.is_file():
                rel = path.relative_to(repo_root).as_posix()
                items.append((path, rel))
    return items


def compute_version(items: list[tuple[Path, str]]) -> str:
    h = hashlib.sha256()
    for path, rel in items:
        st = path.stat()
        h.update(rel.encode("utf-8"))
        h.update(f"\t{st.st_size}\t{int(st.st_mtime_ns)}\n".encode("utf-8"))
    return h.hexdigest()[:16]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packs", default="hd_2x",
                        help="Comma-separated asset packs under assets/ (default: hd_2x)")
    parser.add_argument("--out", default=None,
                        help="Destination APK assets directory (default: android/app/src/main/assets)")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parent.parent
    out_dir = Path(args.out) if args.out else (repo_root / "android" / "app" / "src" / "main" / "assets")
    packs = [p.strip() for p in args.packs.split(",") if p.strip()]

    items = collect_files(repo_root, packs)
    version = compute_version(items)
    manifest_path = out_dir / "asset_manifest.txt"
    expected_rels = {rel for _, rel in items}

    # Fast up-to-date check so incremental Gradle builds stay snappy.
    if manifest_path.is_file():
        first_line = manifest_path.read_text(encoding="utf-8", errors="ignore").splitlines()[:1]
        if first_line == [f"version={version}"] and all((out_dir / rel).is_file() for rel in expected_rels):
            return

    out_dir.mkdir(parents=True, exist_ok=True)
    assets_dst = out_dir / "assets"
    if assets_dst.exists():
        for existing in list(assets_dst.rglob("*")):
            if existing.is_file():
                rel = existing.relative_to(out_dir).as_posix()
                if rel not in expected_rels:
                    existing.unlink()

    lines = [f"version={version}"]
    for src, rel in items:
        dst = out_dir / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        sz = src.stat().st_size
        if not dst.is_file() or dst.stat().st_size != sz or int(dst.stat().st_mtime) < int(src.stat().st_mtime):
            shutil.copy2(src, dst)
        lines.append(f"{rel}\t{sz}")

    manifest_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Staged {len(items)} assets ({packs}) -> {out_dir} [version={version}]")


if __name__ == "__main__":
    main()

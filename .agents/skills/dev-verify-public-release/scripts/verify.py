"""Verify the public huhucapture release and its four downloadable packages."""

import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import runpy
import subprocess
import sys


METADATA_FILES = ("release-manifest.json", "SHA256SUMS.txt")


def project_tools():
    here = Path(__file__).resolve().parent
    root = subprocess.check_output(
        ["git", "-C", str(here), "rev-parse", "--show-toplevel"], text=True, encoding="utf-8"
    ).strip()
    scripts = Path(root) / "scripts"
    sys.path.insert(0, str(scripts))
    return runpy.run_path(str(scripts / "publish-qt-release.py"))


def public_assets(api, release_id, meta):
    assets = {}
    pages = api(f"releases/{release_id}/assets?per_page=100", pages=True)
    for page in pages:
        for item in page:
            name = item["name"]
            digest = item.get("digest") or ""
            meta.require(name not in assets and item.get("state") == "uploaded"
                         and type(item.get("size")) is int and item["size"] > 0
                         and isinstance(digest, str) and digest.startswith("sha256:") and meta.HEX64.fullmatch(digest[7:]),
                         f"Incomplete or duplicate public asset: {name}")
            assets[name] = {"name": name, "size": item["size"], "sha256": digest[7:]}
    return assets


def verify(args):
    tools = project_tools()
    package = tools["package"]
    meta = package.meta
    api = tools["api"]
    version = args.tag.removeprefix("v")
    meta.require(args.tag == "v" + version and meta.VERSION.fullmatch(version), "Expected a stable vX.Y.Z tag")
    meta.require(meta.HEX40.fullmatch(args.source_commit), "Expected a full lowercase source commit SHA")
    ref = api("git/ref/tags/" + args.tag)
    meta.require(ref["ref"] == "refs/tags/" + args.tag and ref["object"]["type"] == "commit"
                 and ref["object"]["sha"] == args.source_commit, "Public tag differs from the expected source commit")
    release = api("releases/tags/" + args.tag)
    meta.require(release.get("draft") is False and release.get("prerelease") is False
                 and release["tag_name"] == args.tag and release["published_at"], "Expected a published stable release")
    meta.require(release.get("target_commitish") == args.source_commit,
                 "Published release target differs from the expected source commit")
    assets = public_assets(api, release["id"], meta)
    names = list(METADATA_FILES)
    names.extend(meta.asset_name(version, kind) for kind in meta.KINDS)
    meta.require(set(names) <= assets.keys(), "A public package, manifest or checksum file is missing")

    if args.download_to is not None:
        folder = args.download_to
        folder.mkdir(parents=True, exist_ok=True)
        meta.require(not any(folder.iterdir()), f"Choose an empty download directory: {folder}")
        command = ["gh", "release", "download", args.tag, "--repo", meta.REPOSITORY, "--dir", str(folder)]
        for name in names:
            command.extend(["--pattern", name])
        subprocess.run(command, check=True, timeout=1800, stdout=sys.stderr)
    else:
        folder = args.from_downloads

    for name in METADATA_FILES:
        meta.require(meta.descriptor(folder / name) == assets[name], f"Local bytes differ from GitHub: {name}")
    expected_sums = "".join(
        f"{assets[name]['sha256']}  {name}\n" for name in sorted(assets) if name != "SHA256SUMS.txt"
    )
    meta.require((folder / "SHA256SUMS.txt").read_bytes() == expected_sums.encode("ascii"),
                 "SHA256SUMS.txt differs from the full published asset list")
    manifest = meta.json_read(folder / "release-manifest.json", 1024 * 1024)
    identity = package.release_identity(manifest)
    meta.require(identity["tag"] == args.tag and identity["sourceCommit"] == args.source_commit,
                 "Manifest tag or source commit differs from the request")
    entries = manifest["assets"]
    meta.require(isinstance(entries, list) and len(entries) == len(meta.KINDS)
                 and {item["packageKind"] for item in entries} == set(meta.KINDS), "Incomplete package matrix")
    packages = []
    for item in entries:
        kind = item["packageKind"]
        platform, arch, _, _ = meta.KINDS[kind]
        meta.require((item["platform"], item["architecture"], item["contentRoot"]) == (platform, arch, kind),
                     f"Unexpected platform, architecture or content root: {kind}")
        info_name = f"build-info-{platform}-{arch}.json"
        meta.require(info_name in assets and item.get("buildInfo") == assets[info_name],
                     f"Published build information differs from the manifest: {info_name}")
        try:
            actual = meta.verify_artifact(folder, item, kind, version)
        except ValueError as error:
            raise ValueError(f"{meta.asset_name(version, kind)}: {error}") from error
        meta.require(actual == assets[actual["name"]], f"Package differs from GitHub: {actual['name']}")
        packages.append(actual)

    if args.expect_latest:
        meta.require(api("releases/latest")["id"] == release["id"], "The requested release is not latest")
    return {
        "release": release["html_url"], "releaseId": release["id"], "tag": args.tag,
        "sourceCommit": args.source_commit, "publishedAt": release["published_at"],
        "verifiedAt": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "latestChecked": args.expect_latest, "publishedAssetCount": len(assets),
        "byteSource": "fresh-download" if args.download_to is not None else "existing-files",
        "manifest": assets["release-manifest.json"], "checksums": assets["SHA256SUMS.txt"], "packages": packages,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("--source-commit", required=True)
    files = parser.add_mutually_exclusive_group(required=True)
    files.add_argument("--download-to", type=Path, help="Download six public files into a new or empty directory")
    files.add_argument("--from-downloads", type=Path, help="Read six existing files and compare with live GitHub data")
    parser.add_argument("--expect-latest", action="store_true", help="Also require GitHub latest to select this release")
    try:
        receipt = verify(parser.parse_args())
    except (OSError, ValueError, KeyError, TypeError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"Public release verification failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(receipt, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Build and verify an ad-hoc signed local Apple Silicon disk image."""
import argparse
import hashlib
import json
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PRODUCT = "huhucapture"
BUNDLE = PRODUCT + ".app"


def run(*args):
    subprocess.run(args, check=True)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def require(value, message):
    if not value:
        raise RuntimeError(message)


def binaries(contents):
    yield contents / "MacOS/huhucapture"
    yield contents / "Library/LoginItems/huhucapture-login.app/Contents/MacOS/huhucapture-login"
    yield from (contents / "Frameworks").glob("*.dylib")
    yield from (contents / "PlugIns").rglob("*.dylib")
    for framework in (contents / "Frameworks").glob("*.framework"):
        yield framework / "Versions/A" / framework.stem


def deploy(app, qt):
    contents = app / "Contents"
    resources = contents / "Resources"
    run(qt / "bin/macdeployqt", app, "-no-codesign", "-no-strip")
    # The SDK's default plugin list can omit the SVG image handler. An
    # opportunistic system OpenSSL installation must not affect this package.
    plugins = contents / "PlugIns"
    (plugins / "tls/libqopensslbackend.dylib").unlink(missing_ok=True)
    shutil.copy2(qt / "plugins/imageformats/libqsvg.dylib", plugins / "imageformats")
    (resources / "translations").mkdir(exist_ok=True)
    shutil.copy2(qt / "translations/qtbase_zh_CN.qm", resources / "translations")
    (resources / "qt.conf").write_text("[Paths]\nPlugins = PlugIns\nTranslations = Resources/translations\n")
    for file in (qt / "sbom").glob("*.spdx.json"):
        if file.name.startswith(("qtbase-", "qtsvg-", "qttranslations-")):
            shutil.copy2(file, resources / "licenses")
    for binary in binaries(contents):
        arch = output("lipo", "-archs", binary).split()
        require("arm64" in arch, f"No arm64 slice in {binary}")
        if len(arch) > 1:
            run("lipo", binary, "-thin", "arm64", "-output", binary)
    # Sign from the leaves up. Never take a developer certificate from the keychain.
    for nested in [*(contents / "Frameworks").glob("*.dylib"),
                   *(contents / "Frameworks").glob("*.framework"),
                   *plugins.rglob("*.dylib"), contents / "Library/LoginItems/huhucapture-login.app", app]:
        run("codesign", "--force", "--sign", "-", "--timestamp=none", nested)


def verify(app):
    run("codesign", "--verify", "--deep", "--strict", app)
    contents = app / "Contents"
    resources = contents / "Resources"
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    login = contents / "Library/LoginItems/huhucapture-login.app/Contents/Info.plist"
    helper = plistlib.loads(login.read_bytes())
    require(helper["CFBundleIdentifier"] == info["CFBundleIdentifier"] + ".login" and helper["LSUIElement"]
            and helper["CFBundleVersion"] == info["CFBundleVersion"], "Login helper identity mismatch")
    marker = json.loads((resources / "installation.json").read_bytes())
    identity = (resources / "build-identity.json").read_bytes()
    version = json.loads((ROOT / "build/version.json").read_bytes())["version"]
    require(info["CFBundleShortVersionString"] == version and info["LSMinimumSystemVersion"] == "15.0" and
            info["CFBundleIdentifier"] == "io.github.NAMEWTA.huhucapture", "Unexpected application identity")
    require(marker == dict(schemaVersion=1, product=PRODUCT, version=version, platform="macos",
                           architecture="arm64", packageKind="dmg"), "Unexpected installation marker")
    main = contents / "MacOS/huhucapture"
    require(b"HUHU_BUILD_IDENTITY_V1\0" + identity + b"\0HUHU_BUILD_IDENTITY_END" in main.read_bytes(),
            "Mach-O build identity does not match installed metadata")
    meta = json.loads(identity)
    require(meta["qtVersion"] == "6.12.1" and meta["cargoLockSha256"] ==
            hashlib.sha256((ROOT / "src/platform/rust/Cargo.lock").read_bytes()).hexdigest(),
            "Mismatched Qt or Rust build inputs")
    require(meta["version"] == version and meta["platform"] == "macos" and meta["architecture"] == "arm64"
            and meta["sourceCommit"] == output("git", "-C", ROOT, "rev-parse", "HEAD")
            and meta["dependencyLockSha256"] == hashlib.sha256((ROOT / "build/dependencies.lock.json").read_bytes()).hexdigest(),
            "Stale build identity")
    require((resources / "licenses/qtbase-6.12.1.spdx.json").is_file(), "Missing Qt SBOM")
    for path in ("Resources/licenses/LICENSE", "Resources/licenses/NOTICE.md", "Resources/huhucapture.icns",
                 "Resources/translations/qtbase_zh_CN.qm", "PlugIns/platforms/libqcocoa.dylib",
                 "PlugIns/tls/libqsecuretransportbackend.dylib", "PlugIns/imageformats/libqsvg.dylib",
                 "Frameworks/libx264.164.dylib", "Frameworks/libavcodec.63.dylib"):
        require((contents / path).is_file(), "Missing " + path)
    for binary in binaries(contents):
        require(output("lipo", "-archs", binary) == "arm64", f"Invalid architecture in {binary}")
        for line in output("otool", "-L", binary).splitlines()[1:]:
            name = line.strip().split(" (compatibility version")[0]
            if name.startswith(("/System/Library/", "/usr/lib/")):
                continue
            target = Path(name.replace("@rpath/", str(contents / "Frameworks") + "/")
                          .replace("@loader_path/", str(binary.parent) + "/")
                          .replace("@executable_path/", str(main.parent) + "/"))
            require(name.startswith("@") and target.is_file() and target.resolve().is_relative_to(contents.resolve()),
                    f"External or missing dependency of {binary}: {name}")
        commands = output("otool", "-l", binary)
        deployment = re.search(r"\bminos (\d+)\.(\d+)", commands)
        require(deployment and tuple(map(int, deployment.groups())) <= (15, 0), f"Invalid minimum OS in {binary}")
        for path in re.findall(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", commands):
            require(path.startswith(("@executable_path/", "@loader_path/")), f"External rpath: {path}")
    # Start Cocoa without requesting screen, audio, clipboard or login access.
    # A control request in a new scope must report that there is no primary.
    with tempfile.TemporaryDirectory(dir="/private/tmp") as profile:
        probe = subprocess.run([main, "--portable-dir=" + profile, "--action=finish-capture"],
                               cwd=profile, env={"PATH": "/usr/bin:/bin", "HOME": profile, "TMPDIR": profile},
                               timeout=12, capture_output=True, text=True)
        require(probe.returncode == 2 and "no running capture instance" in probe.stderr, probe.stderr)
    return version


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--qt", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    destination = args.output.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    stage = destination / "stage"
    run("cmake", "--install", args.build.resolve(), "--component", "Runtime", "--prefix", stage)
    app = stage / BUNDLE
    deploy(app, args.qt.resolve())
    version = verify(app)
    image = destination / f"huhucapture-v{version}-macos-arm64.dmg"
    (stage / "Applications").symlink_to("/Applications")
    run("hdiutil", "create", "-srcfolder", stage, "-volname", PRODUCT, "-format", "UDZO", image)
    run("hdiutil", "verify", image)
    with image.open("rb") as source:
        source.seek(-512, 2)
        require(source.read(12) == bytes.fromhex("6b6f6c79 00000004 00000200"), "Invalid UDIF trailer")
    with tempfile.TemporaryDirectory() as mount:
        run("hdiutil", "attach", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", mount, image)
        try:
            verify(Path(mount) / BUNDLE)
        finally:
            run("hdiutil", "detach", mount)
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    image.with_suffix(".dmg.sha256").write_text(f"{digest}  {image.name}\n")
    print(f"Verified development package: {image} ({digest})")


if __name__ == "__main__":
    main()

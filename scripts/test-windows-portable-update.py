#!/usr/bin/env python3
"""Apply the finalized Windows ZIP from an isolated lower-version native build."""
from __future__ import annotations

import argparse
import ctypes
from ctypes import wintypes
from collections import Counter
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import time
import zipfile

from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
import sys

ROOT = Path(__file__).resolve().parents[1]
OLD = '0.0.0'


def load(name, path):
    spec = spec_from_loader(name, SourceFileLoader(name, str(ROOT / path)))
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


packages = load('portable_update_packages', 'scripts/package-qt.py')
http = load('portable_update_http', 'scripts/test-legacy-update.py')
require = packages.meta.require


def wait(test, message, timeout=90):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = test()
        if value:
            return value
        time.sleep(.1)
    raise RuntimeError(message)


def app_processes(root):
    command = ("[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false); Get-CimInstance Win32_Process -Filter "
               "\"Name='huhucapture.exe' OR Name='recover.exe'\" | "
               'Select-Object ProcessId,ExecutablePath,CommandLine | ConvertTo-Json -Compress')
    result = subprocess.run(['powershell', '-NoProfile', '-Command', command],
                            check=True, stdout=subprocess.PIPE, timeout=30)
    records = json.loads(result.stdout or b'null') or []
    if isinstance(records, dict):
        records = [records]
    return [record for record in records if record.get('ExecutablePath') and
            Path(record['ExecutablePath']).is_relative_to(root)]


def stop_fixture_processes(root):
    for record in app_processes(root):
        subprocess.run(['taskkill', '/F', '/PID', str(record['ProcessId'])], check=False,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)


def fixture_zip(temp, fixture, archive, new_manifest, new_info):
    tree = temp / 'old'
    with zipfile.ZipFile(archive) as source:
        source.extractall(tree)
    shutil.copyfile(fixture, tree / 'huhucapture.exe')
    marker = tree / 'installation.json'
    marker.write_bytes(http.encoded({**json.loads(marker.read_bytes()), 'version': OLD}))
    identity = tree / 'build-identity.json'
    identity.write_bytes(http.encoded({**json.loads(identity.read_bytes()), 'version': OLD,
                                        'developmentOnly': True, 'portableFixture': True}))
    (tree / 'licenses/fixture-retired.txt').write_bytes(b'Owned only by the lower-version test ZIP\n')
    zip_path = temp / packages.meta.asset_name(OLD, 'portable-zip')
    packages.zip_tree(tree, zip_path)
    inventory = packages.meta.inventory(tree, 'portable-zip/')
    asset = {**packages.meta.descriptor(zip_path), 'packageKind': 'portable-zip', 'contentRoot': 'portable-zip'}
    metadata = {key: new_info[key] for key in ('schemaVersion', 'product', 'repository', 'sourceCommit',
                                               'platform', 'architecture', 'dependencies')}
    info = http.encoded({**metadata, 'tag': 'v' + OLD, 'version': OLD,
                         'files': inventory, 'packages': [asset]})
    build_info_name = 'build-info-windows-x64.json'
    old_manifest = {key: new_manifest[key] for key in ('schemaVersion', 'product', 'repository', 'sourceCommit')}
    old_manifest.update({'version': OLD, 'tag': 'v' + OLD, 'assets': [
        {**asset, 'platform': 'windows', 'architecture': 'x64', 'minimumSystem': 'Windows 10 1809 x64',
         'buildInfo': http.descriptor(build_info_name, info)}]})
    assets = {asset['name']: zip_path, build_info_name: info, 'release-manifest.json': http.encoded(old_manifest)}
    return zip_path, info, assets


def make_case(temp, archive, name):
    case = temp / name
    case.mkdir()
    root = case / 'app'
    with zipfile.ZipFile(archive) as handle:
        handle.extractall(root)
    config = case / '配置 profile'
    config.mkdir()
    protected = {
        config / 'config.json': http.encoded({'common': {'language': 'en-US',
            'updateCheckDay': int(time.time()) // 86400, 'fixtureUnknown': '保留'},
            'shortcutKey': {'cap': 'Ctrl+Alt+F11'}, 'lan': {'enabled': False}}),
        config / 'lan/identity.json': b'fixture identity: opaque preserved bytes',
        config / 'media/20261101-123456.png': b'fixture history: opaque preserved bytes',
        root / 'config.json': b'{"fixture":"independent adjacent configuration"}\n',
        root / 'Lang/Custom.fr-FR.json': '{"fixture":"lang"}'.encode('utf-16'),
        root / 'keep.txt': b'root file not in either package',
        root / 'licenses/keep.txt': b'unknown nested file',
    }
    for path, data in protected.items():
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)
    return root, config, protected


def check_preserved(protected):
    for path, original in protected.items():
        require(path.read_bytes() == original, f'Portable update changed user/unknown bytes: {path}')


def run_old(root, config, origin, output, *extra):
    with output.open('wb') as stream:
        return subprocess.run([str(root / 'huhucapture.exe'), '--portable-dir', str(config),
                               '--origin', origin, '--downloads', str(root.parent / 'downloads'), *extra],
                              stdout=stream, stderr=subprocess.STDOUT, timeout=200, cwd=root).returncode


def assert_package(root, files):
    for entry in files:
        if entry['path'].startswith('portable-zip/'):
            path = root / entry['path'].removeprefix('portable-zip/')
            require(path.stat().st_size == entry['size'] and http.sha256(path) == entry['sha256'],
                    f'Installed file differs from the actual package: {entry["path"]}')


def test(options, output, report):
    folder = options.package.resolve()
    manifest_path, = folder.glob('package-manifest-windows-x64.json')
    manifest = packages.meta.json_read(manifest_path, 1024 * 1024)
    packages.verify_release_files(folder, manifest, complete=False)
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    asset, = (item for item in manifest['assets'] if item['packageKind'] == 'portable-zip')
    require(manifest['sourceCommit'] == source and manifest['version'] == packages.read_version(ROOT),
            'The proposed portable ZIP and native fixture must be built from this checkout')
    archive = folder / asset['name']
    build_path = folder / asset['buildInfo']['name']
    new_info = packages.meta.json_read(build_path, 8 * 1024 * 1024)
    target = manifest['version']
    new_assets = {archive.name: archive, build_path.name: build_path, 'release-manifest.json': manifest_path}
    report.update({'sourceCommit': source, 'previousVersion': OLD, 'version': target,
                   'newZip': packages.meta.descriptor(archive),
                   'newManifest': packages.meta.descriptor(manifest_path)})
    with tempfile.TemporaryDirectory(prefix='hcu-') as temporary:
        # Windows runners may expose TEMP using an 8.3 spelling.
        temp = Path(temporary).resolve(strict=True)
        previous, old_info, old_assets = fixture_zip(temp, options.fixture.resolve(), archive, manifest, new_info)
        old_files = json.loads(old_info)['files']
        report['previousZip'] = packages.meta.descriptor(previous)
        report['fixtureExecutable'] = packages.meta.descriptor(options.fixture.resolve())
        old_release_route = '/repos/NAMEWTA/huhucapture/releases/tags/v' + OLD
        routes = {http.LATEST: http.Response(http.encoded(http.release(target, new_assets))),
                  old_release_route: http.Response(http.encoded(http.release(OLD, old_assets)))}
        for version, assets in ((target, new_assets), (OLD, old_assets)):
            for name, body in assets.items():
                routes[f'/NAMEWTA/huhucapture/releases/download/v{version}/{name}'] = http.Response(body)
        expected = [http.LATEST, old_release_route] + [
            f'/NAMEWTA/huhucapture/releases/download/v{version}/{name}'
            for version, assets in ((target, new_assets), (OLD, old_assets)) for name in assets if name != previous.name]
        server = http.Server()
        thread = threading.Thread(target=server.serve_forever, name='actual-portable-upgrade-http')
        thread.start()
        origin = f'http://127.0.0.1:{server.server_address[1]}'
        try:
            for name in ('success', 'locked', 'reparse', 'interrupted'):
                print('Windows portable update case:', name, flush=True)
                server.install(routes)
                root, config, protected = make_case(temp, previous, name)
                state = root / '.huhucapture-update'
                retired = root / 'licenses/fixture-retired.txt'
                attempt = {'case': name, 'passed': False}
                report['cases'].append(attempt)
                try:
                    if name == 'interrupted':
                        old_info_path = temp / 'previous-build-info.json'
                        old_info_path.write_bytes(old_info)
                        result = subprocess.run([str(options.fixture.resolve()), '--portable-dir', str(config),
                            '--old-executable', str(root / 'huhucapture.exe'), '--zip', str(archive),
                            '--zip-size', str(asset['size']), '--zip-sha256', asset['sha256'],
                            '--target-version', target, '--old-build-info', str(old_info_path),
                            '--new-build-info', str(build_path)], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=150)
                        (output / 'interrupted-probe.log').write_bytes(result.stdout)
                        require(result.returncode == 42 and (state / 'pending').is_file() and
                                not (root / 'huhucapture.exe').exists() and
                                json.loads((root / 'installation.json').read_bytes())['version'] == target,
                                'Force the process to stop after the real executable backup and a partial replacement')
                        subprocess.run([str(state / 'recover.exe')], check=True, timeout=120)
                        require((state / 'reverted').is_file(), 'The shipped recovery assistant restored the interrupted tree')
                        assert_package(root, old_files)
                    elif name == 'reparse':
                        external = temp / 'unrelated-licenses'
                        (root / 'licenses').rename(external)
                        subprocess.run(['cmd', '/c', 'mklink', '/J', str(root / 'licenses'), str(external)],
                                       check=True, stdout=subprocess.PIPE)
                        external_files = {path.relative_to(external): http.sha256(path)
                                          for path in external.rglob('*') if path.is_file()}
                        require(run_old(root, config, origin, output / 'reparse-probe.log', '--expect-rejection') == 0,
                                'The real About update must report the unsafe managed path')
                        require(not (state / 'pending').exists() and external_files == {
                            path.relative_to(external): http.sha256(path)
                            for path in external.rglob('*') if path.is_file()}, 'The updater touched files behind a junction')
                        require(http.sha256(root / 'huhucapture.exe') == http.sha256(options.fixture.resolve()),
                                'Prepare failure modified the running executable')
                        os.rmdir(root / 'licenses')
                        external.rename(root / 'licenses')
                    else:
                        if name == 'success':
                            interrupted = subprocess.run([str(options.fixture.resolve()), '--interrupt-before-lock',
                                '--old-executable', str(root / 'huhucapture.exe')], check=False, timeout=30)
                            require(interrupted.returncode == 43 and state.is_dir() and not list(state.iterdir()),
                                    'Interrupt real workspace creation before the lock exists')
                            attempt['recoveredMissingLock'] = True
                        handle = None
                        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
                        kernel.CreateFileW.restype = wintypes.HANDLE
                        kernel.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                            wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
                        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
                        if name == 'locked':
                            handle = kernel.CreateFileW(str(retired), 0x80000000, 1, None, 3, 0, None)
                            require(handle not in (None, ctypes.c_void_p(-1).value), 'Lock the real installed file against delete')
                        try:
                            require(run_old(root, config, origin, output / f'{name}-probe.log') == 0,
                                    'The older application finished draining after its production About button was clicked')
                            receipt = 'reverted' if name == 'locked' else 'committed'
                            wait(lambda: (state / receipt).is_file(), f'Portable assistant did not write {receipt}')
                        finally:
                            if handle is not None:
                                kernel.CloseHandle(handle)
                        expected_files = old_files if name == 'locked' else new_info['files']
                        assert_package(root, expected_files)
                        require(retired.exists() == (name == 'locked'), 'Old-only file retirement had the wrong outcome')
                        attempt['processes'] = wait(lambda: [
                            process for process in app_processes(root)
                            if Path(process['ExecutablePath']) == root / 'huhucapture.exe'
                            and config.name in process['CommandLine']], 'Restart at the original executable and portable scope', 30)
                        if name == 'success':
                            wait(lambda: not list(state.glob('old-[0-9]*')), 'Completed startup did not retire backups')
                    if name != 'interrupted':
                        requests = server.seen()
                        require(Counter(requests) == Counter(expected), 'Unexpected requests from the native update operation')
                        attempt['requests'] = requests
                    check_preserved(protected)
                    attempt['preservedFiles'] = sorted(str(path.relative_to(root.parent)) for path in protected)
                    attempt['passed'] = True
                finally:
                    stop_fixture_processes(root)
        finally:
            server.shutdown()
            server.server_close()
            thread.join()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    options = parser.parse_args()
    require(sys.platform == 'win32', 'Portable update acceptance uses native Windows')
    output = options.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    report = {'passed': False, 'cases': []}
    try:
        test(options, output, report)
        report['passed'] = True
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        (output / 'result.json').write_bytes(http.encoded(report))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

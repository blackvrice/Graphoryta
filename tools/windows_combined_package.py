#!/usr/bin/env python3
"""Windows x64 combined Graphoryta SDK package: D3D12 + Vulkan in one Graphoryta::Core, Debug and Release in one prefix.

Single-backend historical release candidates (windows_release_candidate.py, P7-PKG-13) remain preserved.
This package ships both Windows backends (D3D12 + Vulkan) in Debug (/MDd, GraphorytaCored.lib) and
Release (/MD, GraphorytaCore.lib) with embedded debug info (/Z7), plus legacy GraphicsSDK::Core CMake
and <graphics/...> forwarding compatibility.

    python tools/windows_combined_package.py build --output out/graphoryta-combined [--vulkan-headers <checkout>]
    python tools/windows_combined_package.py check --zip <package.zip> --sha256 <hex>
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONFIGS = ('Debug', 'Release')
GENERATOR = ['-G', 'Visual Studio 17 2022', '-A', 'x64']
SOURCE_PATHS = ['include', 'src', 'cmake', 'CMakeLists.txt']

CONSUMER_CMAKE = """cmake_minimum_required(VERSION 3.25)
project(GraphorytaCombinedConsumer LANGUAGES CXX)
find_package(Graphoryta {version} EXACT CONFIG REQUIRED)
find_package(GraphicsSDK {version} EXACT CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE Graphoryta::Core GraphicsSDK::Core)
target_compile_features(consumer PRIVATE cxx_std_23)
"""

CONSUMER_MAIN = """#include <graphoryta/graphoryta.hpp>
#include <graphics/Graphics.hpp>

#include <iostream>
#include <string_view>
#include <type_traits>

static_assert(std::is_same_v<graphoryta::DeviceDesc, gfx::DeviceDesc>);

int main(int argc, char** argv) {
    if (argc != 2 || graphoryta::version != std::string_view(argv[1]) ||
        gfx::version != graphoryta::version ||
        !graphoryta::backendCompiled(graphoryta::Backend::D3D12) ||
        !graphoryta::backendCompiled(graphoryta::Backend::Vulkan) ||
        graphoryta::backendCompiled(graphoryta::Backend::Metal))
        return 1;
    std::cout << "PASS d3d12+vulkan " << graphoryta::version << ' '
              << graphoryta::buildFingerprint() << '\\n';
}
"""


def fail(message: str) -> None:
    raise SystemExit(f'windows_combined_package: {message}')


def run(log: Path, command: list) -> str:
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True, encoding='utf-8', errors='replace')
    log.write_text(result.stdout + result.stderr, encoding='utf-8')
    if result.returncode != 0:
        fail(f'{" ".join(str(c) for c in command)} failed ({result.returncode}) — see {log}')
    return result.stdout


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def git(*args: str) -> str:
    return subprocess.run(['git', '-C', str(ROOT), *args], capture_output=True, text=True, check=True).stdout.strip()


def files_of(prefix: Path) -> dict:
    return {p.relative_to(prefix).as_posix(): dict(bytes=p.stat().st_size, sha256=sha256(p))
            for p in sorted(prefix.rglob('*')) if p.is_file()}


def consumer(work: Path, prefix: Path, version: str) -> list:
    source = work / 'consumer'
    source.mkdir()
    (source / 'CMakeLists.txt').write_text(CONSUMER_CMAKE.format(version=version), encoding='utf-8')
    (source / 'main.cpp').write_text(CONSUMER_MAIN, encoding='utf-8')
    build = work / 'consumer-build'
    run(work / 'consumer-configure.log', ['cmake', '-S', source, '-B', build, *GENERATOR, f'-DCMAKE_PREFIX_PATH={prefix}'])
    results = []
    for config in CONFIGS:
        run(work / f'consumer-build-{config}.log', ['cmake', '--build', build, '--config', config])
        output = run(work / f'consumer-run-{config}.log', [build / config / 'consumer.exe', version]).strip()
        if not output.startswith('PASS d3d12+vulkan'):
            fail(f'{config} consumer: {output!r}')
        results.append(dict(config=config, output=output))
    return results


def build(args: argparse.Namespace) -> None:
    dirty = git('status', '--porcelain', '--', *SOURCE_PATHS)
    if dirty:
        fail(f'source tree is dirty:\n{dirty}')
    commit = git('rev-parse', 'HEAD')
    headers = Path(args.vulkan_headers).resolve()
    if not (headers / 'include/vulkan/vulkan_core.h').exists():
        fail(f'Vulkan-Headers not found at {headers} (docs/VULKAN.md)')
    output = Path(args.output).resolve()
    if output.exists():
        fail(f'{output} exists — choose a new output directory')
    work = output / 'work'
    prefix = output / 'prefix'
    work.mkdir(parents=True)
    sdk_build = work / 'sdk-build'
    configured = run(work / 'sdk-configure.log', [
        'cmake', '-S', ROOT, '-B', sdk_build, *GENERATOR,
        '-DGRAPHORYTA_BUILD_TESTS=OFF', '-DGRAPHORYTA_BUILD_EXAMPLES=OFF',
        '-DGRAPHORYTA_ENABLE_D3D12=ON', '-DGRAPHORYTA_ENABLE_VULKAN=ON',
        '-DGRAPHORYTA_ENABLE_METAL=OFF', '-DGRAPHORYTA_VULKAN_XCB=OFF',
        '-DGRAPHORYTA_DXC_INCLUDE_DIR=', f'-DGRAPHORYTA_VULKAN_HEADERS={headers}',
        '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded'])
    compiler = re.search(r'CXX compiler identification is MSVC ([0-9.]+)', configured)
    windows_sdk = re.search(r'Selecting Windows SDK version ([0-9.]+)', configured)
    cache = (sdk_build / 'CMakeCache.txt').read_text(encoding='utf-8')
    version, = re.findall(r'^CMAKE_PROJECT_VERSION:STATIC=(\d+\.\d+\.\d+)$', cache, re.MULTILINE)
    for config in CONFIGS:
        run(work / f'sdk-build-{config}.log', ['cmake', '--build', sdk_build, '--config', config, '--parallel'])
        run(work / f'sdk-install-{config}.log', ['cmake', '--install', sdk_build, '--config', config, '--prefix', prefix])
    for name in ('GraphorytaCore.lib', 'GraphorytaCored.lib'):
        if not (prefix / 'lib' / name).exists():
            fail(f'install is missing lib/{name}')
    notice = prefix / 'share/Graphoryta/third_party/Vulkan-Headers'
    notice.mkdir(parents=True)
    shutil.copy2(headers / 'LICENSE.md', notice / 'LICENSE.md')
    headers_commit = subprocess.run(['git', '-C', str(headers), 'rev-parse', 'HEAD'], capture_output=True, text=True)
    package = dict(
        schema_version=2,
        name='Graphoryta',
        legacy_compat_name='GraphicsSDK',
        version=version,
        abi_version=3,
        os='windows',
        arch='x64',
        compiler='msvc',
        platform='windows-x64',
        backends=['d3d12', 'vulkan'],
        configurations=list(CONFIGS),
        crt=dict(Debug='MDd', Release='MD'),
        required_dependencies=[],
        optional_dependencies=['Axiontela (not linked in core package)'],
        source_commit=commit,
        msvc=compiler[1] if compiler else None,
        windows_sdk=windows_sdk[1] if windows_sdk else None,
        vulkan_headers_commit=headers_commit.stdout.strip() or None,
    )
    (prefix / 'share/Graphoryta/package.json').write_text(json.dumps(package, indent=2) + '\n', encoding='utf-8')

    # Relocated consumer smoke test (verifies zero hardcoded build paths)
    name = f'Graphoryta-{version}-windows-x64-msvc-d3d12-vulkan-{commit[:12]}'
    archive = output / f'{name}.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path in sorted(prefix.rglob('*')):
            if path.is_file():
                z.write(path, f'{name}/{path.relative_to(prefix).as_posix()}')
    with tempfile.TemporaryDirectory(prefix='graphoryta combined ') as temp:
        relocated = Path(temp) / 'relocated sdk'
        with zipfile.ZipFile(archive) as z:
            z.extractall(relocated)
        smoke = consumer(work, relocated / name, version)
    digest = sha256(archive)
    (output / f'{name}.zip.sha256').write_text(f'{digest}  {archive.name}\n', encoding='utf-8')
    manifest = dict(package=package, zip=dict(name=archive.name, bytes=archive.stat().st_size, sha256=digest),
                    files=files_of(prefix), relocated_consumer=smoke)
    (output / f'{name}.manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'{archive}\nsha256 {digest}')
    for row in smoke:
        print(f'{row["config"]}: {row["output"]}')


def check(args: argparse.Namespace) -> None:
    archive = Path(args.zip)
    digest = sha256(archive)
    if digest != args.sha256.lower():
        fail(f'{archive.name}: sha256 {digest} != {args.sha256}')
    with zipfile.ZipFile(archive) as z:
        names = z.namelist()
    for need in (
        'lib/GraphorytaCore.lib',
        'lib/GraphorytaCored.lib',
        'lib/cmake/Graphoryta/GraphorytaConfig.cmake',
        'lib/cmake/Graphoryta/GraphorytaDependency.cmake',
        'lib/cmake/GraphicsSDK/GraphicsSDKConfig.cmake',
        'share/Graphoryta/package.json',
    ):
        if not any(n.endswith('/' + need) for n in names):
            fail(f'{archive.name}: missing {need}')
    print(f'{archive.name}: OK ({len(names)} files)')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = parser.add_subparsers(dest='command', required=True)
    b = sub.add_parser('build')
    b.add_argument('--output', required=True)
    b.add_argument('--vulkan-headers', default=str(ROOT / '.deps/Vulkan-Headers'))
    c = sub.add_parser('check')
    c.add_argument('--zip', required=True)
    c.add_argument('--sha256', required=True)
    args = parser.parse_args()
    (build if args.command == 'build' else check)(args)


if __name__ == '__main__':
    sys.exit(main())

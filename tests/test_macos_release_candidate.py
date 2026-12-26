"""Check architecture and identity rejection for the macOS release candidate."""

import json
import pathlib
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'tools'))
import macos_metal_package as metal
import macos_release_candidate as release


def member(name, data):
    long_name = name.encode('ascii') + b'\0'
    payload = long_name + data
    header = f'#1/{len(long_name):<13}{0:<12}{0:<6}{0:<6}{644:<8}{len(payload):<10}`\n'
    return header.encode('ascii') + payload + (b'\n' if len(payload) % 2 else b'')


def mach_object(arch, file_type=release.MH_OBJECT):
    return struct.pack('<8I', release.MH_MAGIC_64, release.CPU_TYPES[arch], 0, file_type, 0, 0, 0, 0)


def static_archive(arch, replacement=None):
    objects = dict.fromkeys(sorted(release.OBJECTS), mach_object(arch))
    if replacement is not None:
        objects['Metal.cpp.o'] = replacement
    return (release.ARCHIVE_MAGIC + member('__.SYMDEF', b'fixture')
            + b''.join(member(name, data) for name, data in objects.items()))


def audited_package(root, layout, arch, header_version='0.3.1', config_versions=None):
    """Write one SDK ZIP and the audit files read by the candidate tool."""
    members = dict.fromkeys(metal.package_files(layout), b'fixture')
    members[layout.library] = static_archive(arch)
    members[layout.version_header] = f'inline constexpr std::string_view version = "{header_version}";\n'.encode()
    for index, path in enumerate(layout.version_files):
        version = (config_versions or ['0.3.1'] * 2)[index]
        members[path] = f'set(PACKAGE_VERSION "{version}")\n'.encode()
    prefix = root / 'prefix'
    audit = root / 'audit'
    (audit / 'package-config').mkdir(parents=True)
    payload = []
    for name, data in sorted(members.items()):
        path = prefix / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        payload.append(dict(path=name, bytes=len(data), sha256=release.sha(path)))
        if name in layout.configs:
            (audit / 'package-config' / path.name).write_bytes(data)
    archive = root / 'sdk.zip'
    metal.package_zip(prefix, archive, payload)
    (audit / 'consumer-cache.txt').write_text('CMAKE_BUILD_TYPE:STRING=Release\n', encoding='utf-8')
    receipt = dict(architecture=arch, source_commit='a' * 40, github_run_id='1', SDK_source_fingerprint='b' * 64,
                   zip_sha256=release.sha(archive), payload=payload)
    (audit / 'receipt.json').write_text(json.dumps(receipt), encoding='utf-8')
    return audit, release.sha(audit / 'receipt.json'), archive


def native_consumer(audit, archive):
    """Stand in for the replay of recorded native commands, which needs real macOS evidence."""
    return dict(architecture=release.read(audit / 'receipt.json')['architecture'], physical_GPU_accepted=False)


class MacOSReleaseCandidate(unittest.TestCase):
    def test_both_native_architectures(self):
        for arch in release.CPU_TYPES:
            with self.subTest(arch=arch):
                objects = release.archive_objects(static_archive(arch), arch)
                self.assertEqual(objects.keys(), release.OBJECTS)
                self.assertEqual(objects['Metal.cpp.o']['bytes'], release.MACH_HEADER_SIZE)

    def test_rejects_wrong_architecture_in_a_single_object(self):
        data = static_archive('arm64', mach_object('x86_64'))
        with self.assertRaisesRegex(ValueError, 'thin arm64.*Metal.cpp.o'):
            release.archive_objects(data, 'arm64')

    def test_rejects_truncated_duplicate_or_non_object_archive_members(self):
        data = static_archive('arm64')
        duplicate = member('Metal.cpp.o', mach_object('arm64'))
        for invalid in (data[:-2], data + duplicate, static_archive('arm64', mach_object('arm64', file_type=2))):
            with self.subTest(length=len(invalid)), self.assertRaises(ValueError):
                release.archive_objects(invalid, 'arm64')

    def test_rejects_a_receipt_that_does_not_match_its_pin(self):
        with tempfile.TemporaryDirectory() as temp:
            audit = pathlib.Path(temp)
            (audit / 'receipt.json').write_bytes(b'{}')
            with self.assertRaisesRegex(ValueError, 'receipt SHA-256 differs'):
                release.pin_receipt(audit, '0' * 64, 'arm64')

    def test_rejects_mixed_runs_before_writing_output(self):
        with tempfile.TemporaryDirectory() as temp:
            output = pathlib.Path(temp) / 'candidate'
            inputs = (None, None, pathlib.Path('unused.zip'))
            reports = [({'github_run_id': run}, {}) for run in ('1', '2')]
            with patch.object(release, 'inspect_package', side_effect=reports):
                with self.assertRaisesRegex(ValueError, 'must share one version, source, and CI run'):
                    release.candidate(inputs, inputs, output)
            self.assertFalse(output.exists())

    def test_packs_and_checks_both_package_layouts(self):
        for layout in (metal.LEGACY, metal.CURRENT):
            with self.subTest(layout=layout.name), tempfile.TemporaryDirectory() as temp:
                root = pathlib.Path(temp)
                inputs = [audited_package(root / arch, layout, arch) for arch in ('arm64', 'x86_64')]
                output = root / 'candidate'
                with patch.object(release, 'check', side_effect=native_consumer):
                    manifest = release.candidate(*inputs, output)
                    checked = release.candidate(*((audit, pin, None) for audit, pin, _ in inputs), output)
                self.assertEqual(manifest, checked)
                self.assertEqual(manifest['version'], '0.3.1')
                for arch, record in manifest['packages'].items():
                    self.assertTrue(record['package']['name'].startswith(f'{layout.name}-0.3.1-macos-{arch}-metal-release-'))

    def test_header_and_every_cmake_config_must_share_one_version(self):
        for name, versions, error in (('header', dict(header_version='0.3.0'), 'Public SDK version differs'),
                                      ('compat', dict(config_versions=['0.3.1', '0.3.0']), 'CMake package versions differ')):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as temp:
                root = pathlib.Path(temp)
                audit, pin, archive = audited_package(root, metal.CURRENT, 'arm64', **versions)
                with patch.object(release, 'check', side_effect=native_consumer):
                    with self.assertRaisesRegex(ValueError, error):
                        release.inspect_package('arm64', audit, pin, archive, root)

    def test_cmake_version_must_be_unique(self):
        version = 'set(PACKAGE_VERSION "0.0.1")\n'
        self.assertEqual(release.package_version(version), '0.0.1')
        with self.assertRaisesRegex(ValueError, 'Expected one CMake package version'):
            release.package_version(version * 2)


if __name__ == '__main__':
    unittest.main()

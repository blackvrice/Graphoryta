"""Regressions for the common checks on top of platform-specific ZIP verification."""

import hashlib
import pathlib
import sys
import tempfile
import unittest
import zipfile
from unittest.mock import patch

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parents[1] / 'tools'), str(pathlib.Path(__file__).resolve().parent)]
import release_candidate_audit as audit
from package_layout import CURRENT, LEGACY
from test_macos_release_candidate import audited_package, native_consumer


class ReleaseCandidateAudit(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = pathlib.Path(tmp.name)

    def test_manifest_rejects_wrong_pin_and_duplicate_json_keys(self):
        path = self.root / 'manifest.json'
        valid = b'{"schema_version": 1}'
        path.write_bytes(valid)
        self.assertEqual(audit.pinned_manifest(self.root, hashlib.sha256(valid).hexdigest()), {'schema_version': 1})
        with self.assertRaisesRegex(ValueError, 'manifest SHA-256 differs'):
            audit.pinned_manifest(self.root, '0' * 64)
        duplicate = b'{"schema_version": 1, "schema_version": 1}'
        path.write_bytes(duplicate)
        with self.assertRaisesRegex(ValueError, 'Duplicate JSON field'):
            audit.pinned_manifest(self.root, hashlib.sha256(duplicate).hexdigest())

    def windows_sdk(self, layout, version):
        members = dict.fromkeys(layout.common_files, b'fixture')
        members[layout.windows_library] = b'windows archive'
        members[layout.third_party_notice] = b'pinned Apache-2.0 notices'
        members.update(dict.fromkeys(layout.version_files, b'set(PACKAGE_VERSION "0.0.1")\r\n'))
        members[layout.version_header] = f'inline constexpr std::string_view version = "{version}";\r\n'.encode()
        path = self.root / f'{layout.name}.zip'
        with zipfile.ZipFile(path, 'w') as archive:
            for key, data in members.items():
                archive.writestr(key, data)
        return path, {key: dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
                      for key, data in members.items()}

    def test_vulkan_notice_is_required_for_the_profile(self):
        for layout in (LEGACY, CURRENT):
            with self.subTest(layout=layout.name):
                path, payload = self.windows_sdk(layout, '0.0.1')
                result = audit.inspect_sdk(path, payload, layout.windows_library, '0.0.1', third_party=True)
                self.assertEqual(set(result['notices']), {layout.notice, layout.third_party_notice})
                del payload[layout.third_party_notice]
                with self.assertRaisesRegex(ValueError, 'required notice differs'):
                    audit.inspect_sdk(path, payload, layout.windows_library, '0.0.1', third_party=True)

    def test_version_must_match_public_header_and_cmake_config(self):
        for layout in (LEGACY, CURRENT):
            with self.subTest(layout=layout.name):
                path, payload = self.windows_sdk(layout, '0.0.2')
                with self.assertRaisesRegex(ValueError, 'version differs from the installed'):
                    audit.inspect_sdk(path, payload, layout.windows_library, '0.0.1', third_party=True)

    def test_macos_candidates_in_both_layouts(self):
        for layout in (LEGACY, CURRENT):
            with self.subTest(layout=layout.name):
                root = self.root / layout.name
                inputs = [audited_package(root / arch, layout, arch) for arch in ('arm64', 'x86_64')]
                output = root / 'candidate'
                with patch.object(audit.macos, 'check', side_effect=native_consumer):
                    manifest = audit.macos.candidate(*inputs, output)
                profiles = audit.macos_profiles(output, manifest)
                self.assertEqual(set(profiles), {'macos-arm64-metal-release', 'macos-x86_64-metal-release'})
                for profile in profiles.values():
                    self.assertEqual((profile['version'], set(profile['notices'])), ('0.3.1', {layout.notice}))
                del manifest['packages']['arm64']['payload'][0]
                with self.assertRaisesRegex(ValueError, 'required notice differs'):
                    audit.macos_profiles(output, manifest)

    def test_xcb_manifest_cannot_fill_headless_slot_even_when_pinned(self):
        for layout in (LEGACY, CURRENT):
            source = dict(version='0.0.1', source_commit='a' * 40, sdk_source_fingerprint='b' * 64,
                          profile=audit.linux.XCB_PROFILE, build_flags=audit.linux.build_flags(layout, xcb=True),
                          payload=[dict(path=layout.library)])
            with self.subTest(layout=layout.name), self.assertRaisesRegex(ValueError, 'Linux split profile'):
                audit.linux_profile(self.root, {'source': source}, xcb=False)


if __name__ == '__main__':
    unittest.main()

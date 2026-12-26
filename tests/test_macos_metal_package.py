"""Reject foreign compiler/linker inputs when replaying macOS package evidence."""

import pathlib
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
import macos_metal_package as package


class MetalPackage(unittest.TestCase):
    def test_zip_rejects_an_extra_vendor_binary_even_with_matching_outer_hash(self):
        for layout in (package.LEGACY, package.CURRENT):
            with self.subTest(layout=layout.name), tempfile.TemporaryDirectory() as tmp:
                root = pathlib.Path(tmp)
                manifest = []
                for name in sorted(layout.files):
                    path = root/name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(b'fixture')
                    manifest.append(dict(path=name, bytes=7, sha256=package.sha(path)))
                archive = root/'sdk.zip'
                package.package_zip(root, archive, manifest)
                package.verify_zip(archive, manifest, package.sha(archive), layout)
                with zipfile.ZipFile(archive, 'a') as zip_file:
                    zip_file.writestr('lib/libLLGL.a', b'external')
                with self.assertRaises(ValueError):
                    package.verify_zip(archive, manifest, package.sha(archive), layout)

    def test_layouts_match_the_sources_and_keep_released_packages_unchanged(self):
        self.assertEqual(package.LEGACY.files, package.PAYLOAD_FILES)
        include = package.ROOT/'include'
        self.assertEqual({p.relative_to(include).as_posix() for p in include.rglob('*.hpp')}, set(package.CURRENT.headers))
        for layout in (package.LEGACY, package.CURRENT):
            names = [pathlib.PurePosixPath(p).name for p in layout.configs]
            self.assertEqual(len(names), len(set(names)))  # Saved evidence stores the config files in one folder.

    def test_dependency_audit_allows_spaces_and_rejects_source_leakage(self):
        def deps(header):
            return f'consumer.o: #deps 2, deps mtime 100 (VALID)\n    /tmp/new source/Consumer.cpp\n    {header}\n\n'
        own = {'/tmp/new source/Consumer.cpp', '/tmp/new SDK/include/graphics/Device.hpp'}
        self.assertEqual(package.dependencies(deps('/tmp/new SDK/include/graphics/Device.hpp'), ['consumer.o'], own, ('/Xcode/SDK',)),
                         dict(own=2, system=0))
        for path in ('/repo/include/graphics/Device.hpp', '/Xcode/SDK/../../external/Device.hpp'):
            with self.assertRaises(ValueError):
                package.dependencies(deps(path), ['consumer.o'], own, ('/Xcode/SDK',))

    def test_link_map_must_use_relocated_archive(self):
        lib = '/tmp/new SDK/lib/libGraphicsSDKCore.a'
        text = f'# Object files:\n[  0] linker synthesized\n[  1] consumer.o\n[  2] {lib}(Backend.cpp.o)\n[  3] {lib}(Metal.cpp.o)\n# Sections:\n'
        self.assertEqual(package.linker(text, lib, 'consumer.o', '/Xcode/SDK', '/tmp/build'), ['Backend.cpp.o', 'Metal.cpp.o'])
        with self.assertRaises(ValueError):
            package.linker(text.replace(lib, '/repo/build/libGraphicsSDKCore.a'), lib, 'consumer.o', '/Xcode/SDK', '/tmp/build')

    def test_framework_export_cannot_capture_xcode_path(self):
        for layout in (package.LEGACY, package.CURRENT):
            with self.subTest(layout=layout.name), tempfile.TemporaryDirectory() as tmp:
                folder = pathlib.Path(tmp)
                for config in layout.configs:
                    (folder/pathlib.PurePosixPath(config).name).write_text('', encoding='utf-8')
                (folder/f'{layout.name}Targets-release.cmake').write_text('${_IMPORT_PREFIX}/'+layout.library, encoding='utf-8')
                targets = folder/f'{layout.name}Targets.cmake'
                targets.write_text('-framework Foundation;-framework QuartzCore;-framework Metal;-framework CoreGraphics', encoding='utf-8')
                package.exports(folder, layout)
                targets.write_text('-framework Foundation;-framework QuartzCore;/Applications/Xcode.app/Metal.framework', encoding='utf-8')
                with self.assertRaises(ValueError):
                    package.exports(folder, layout)

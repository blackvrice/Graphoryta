"""Keep the shared package layouts in step with the installed SDK files."""

import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from package_layout import CURRENT, LEGACY, layout_of


class PackageLayout(unittest.TestCase):
    def test_current_headers_match_the_source_tree(self):
        include = ROOT / 'include'
        self.assertEqual({p.relative_to(include).as_posix() for p in include.rglob('*.hpp')}, set(CURRENT.headers))
        version = re.compile(r'^inline constexpr std::string_view version = ', re.M)
        self.assertRegex((ROOT / CURRENT.version_header).read_text(encoding='utf-8'), version)

    def test_released_file_lists_stay_fixed(self):
        self.assertEqual((len(LEGACY.common_files), len(CURRENT.common_files)), (18, 35))
        self.assertEqual((LEGACY.library, LEGACY.windows_library), ('lib/libGraphicsSDKCore.a', 'lib/GraphicsSDKCore.lib'))
        self.assertEqual((CURRENT.library, CURRENT.windows_library),
                         ('lib/libGraphorytaCore.a', 'lib/GraphorytaCore.lib'))
        self.assertEqual((len(LEGACY.version_files), len(CURRENT.version_files)), (1, 2))

    def test_layout_is_named_from_any_platform_package(self):
        for layout in (LEGACY, CURRENT):
            for library in (layout.library, layout.windows_library):
                self.assertIs(layout_of(layout.common_files | {library}), layout)
        self.assertFalse(any(CURRENT.name in path for path in LEGACY.common_files))


if __name__ == '__main__':
    unittest.main()

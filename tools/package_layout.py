"""Installed SDK file layouts before and after the Graphoryta rename."""

import dataclasses


COMPAT = 'lib/cmake/GraphicsSDK/'
_HEADERS = ('Backend', 'Bindings', 'CommandList', 'CommandQueue', 'Device', 'Graphics', 'Pipeline', 'RenderPass',
            'Resources', 'Shader', 'Surface', 'SwapChain', 'Types')


@dataclasses.dataclass(frozen=True)
class Layout:
    name: str
    option_prefix: str
    version_header: str
    configs: tuple
    headers: frozenset

    @property
    def library(self):
        return f'lib/lib{self.name}Core.a'

    @property
    def windows_library(self):
        return f'lib/{self.name}Core.lib'

    @property
    def notice(self):
        return f'share/{self.name}/LICENSE'

    @property
    def third_party_notice(self):
        return f'share/{self.name}/THIRD_PARTY_NOTICES.txt'

    @property
    def version_files(self):
        return tuple(p for p in self.configs if p.endswith('ConfigVersion.cmake'))

    @property
    def common_files(self):
        """Every installed file except the platform library and any third-party notice."""
        return {self.notice, *self.configs, *('include/' + h for h in self.headers)}


# The 0.0.1 candidates and saved evidence use GraphicsSDK. Later packages use Graphoryta plus compatibility files.
LEGACY = Layout('GraphicsSDK', 'GFX_', 'include/graphics/Backend.hpp',
                tuple(f'{COMPAT}GraphicsSDK{p}.cmake' for p in ('Config', 'ConfigVersion', 'Targets', 'Targets-release')),
                frozenset(f'graphics/{h}.hpp' for h in _HEADERS))
CURRENT = Layout('Graphoryta', 'GRAPHORYTA_', 'include/graphoryta/Backend.hpp',
                 (*(f'lib/cmake/Graphoryta/Graphoryta{p}.cmake'
                    for p in ('Config', 'ConfigVersion', 'Dependency', 'Targets', 'Targets-release')),
                  *(f'{COMPAT}GraphicsSDK{p}.cmake' for p in ('Config', 'ConfigVersion'))),
                 frozenset(f'{folder}/{h}.hpp' for folder in ('graphics', 'graphoryta') for h in _HEADERS)
                 | {'graphoryta/graphoryta.hpp'})


def layout_of(paths):
    """Name the layout only; callers still compare the paths with its exact file list."""
    return CURRENT if any(CURRENT.name in path for path in paths) else LEGACY

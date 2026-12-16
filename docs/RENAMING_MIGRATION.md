# GraphicsSDK → Graphoryta 마이그레이션 가이드

이 문서는 기존 `GraphicsSDK` 소비자가 **Graphoryta**로 전환할 때 필요한 소스·빌드·ABI 변경 사항과 호환성 계층을 정리한다.

## 1. 식별자 매핑

| 항목 | 기존 (`GraphicsSDK`) | 신규 (`Graphoryta`) | 호환성 계층 |
| --- | --- | --- | --- |
| GitHub 저장소 | `blackvrice/GraphicsSDK` | `blackvrice/Graphoryta` | GitHub Rename 자동 리다이렉트 |
| CMake 프로젝트 | `GraphicsSDK` | `Graphoryta` | `GraphicsSDKConfig.cmake` 위임 |
| CMake 타겟 | `GraphicsSDK::Core` | `Graphoryta::Core` | `INTERFACE IMPORTED` 위임(중복 링크 방지) |
| 정적 라이브러리 | `GraphicsSDKCore.lib` / `libGraphicsSDKCore.a` | `GraphorytaCore.lib` / `libGraphorytaCore.a` | 신규 ABI로 재링크 필요 |
| 네임스페이스 | `namespace gfx` | `namespace graphoryta` | `Types.hpp`의 `namespace gfx = graphoryta;` |
| 공개 헤더 | `<graphics/Graphics.hpp>` | `<graphoryta/graphoryta.hpp>` | `include/graphics/*.hpp` 최소 포워딩 헤더 |
| CMake 옵션 | `GFX_*` | `GRAPHORYTA_*` | 레거시 옵션 지원(불일치 시 `FATAL_ERROR`) |
| 버전 매크로 | `GFX_VERSION_*` | `GRAPHORYTA_VERSION_*` | `Backend.hpp`에서 매크로 별칭 유지 |

## 2. CMake 전환

```cmake
# 기존 (호환성 기간 동안 동작)
find_package(GraphicsSDK CONFIG REQUIRED)
target_link_libraries(MyApp PRIVATE GraphicsSDK::Core)

# 신규 권장
find_package(Graphoryta CONFIG REQUIRED)
target_link_libraries(MyApp PRIVATE Graphoryta::Core)
```

`GraphicsSDKConfig.cmake`는 내부적으로 `Graphoryta` 패키지를 찾고 `GraphicsSDK::Core`를 `Graphoryta::Core`에 대한 `INTERFACE IMPORTED` 타겟으로 연결한다. 따라서 하나의 실행 파일이 `Graphoryta::Core`와 `GraphicsSDK::Core`를 동시에 링크해도 `GraphorytaCore` 정적 라이브러리가 중복 링크되지 않는다.

## 3. C++ 소스 전환

```cpp
// 신규 권장
#include <graphoryta/graphoryta.hpp>
graphoryta::DeviceDesc desc{};
```

- `namespace gfx = graphoryta;`는 단일 공통 헤더 `include/graphoryta/Types.hpp`에서 관리한다.
- 레거시 `gfx` 별칭을 비활성화하려면 `GRAPHORYTA_DISABLE_LEGACY_GFX_NAMESPACE`를 정의한다.
- **주의**: 소비자 코드가 `namespace gfx { ... }`로 네임스페이스를 다시 여는(reopen) 패턴을 사용한다면 `namespace gfx = graphoryta;` 별칭만으로는 컴파일되지 않으므로 `namespace graphoryta { ... }`로 수정해야 한다.

## 4. 바이너리·ABI 및 데이터 호환성

- **소스 호환성 vs ABI 호환성**: 네임스페이스가 `gfx`에서 `graphoryta`로 변경되면서 모든 C++ 맹글링 심볼이 변경되었다. 기존 `GraphicsSDKCore` 바이너리와 `GraphorytaCore` 바이너리는 ABI 호환되지 않으므로 모든 소비자는 신규 패키지로 재빌드해야 한다.
- **보존된 포맷**: 파이프라인 캐시 매직값 `GFXPC001`, 셰이더 바이너리 포맷, Metal 셰이더 엔트리(`gfx_vertex`/`gfx_fragment`/`gfx_compute`), Native Interop 계약, 과거 벤치마크 원자료 및 검증 리플레이(`benchmarks/reports/validation/*/verify.py`)는 변경하지 않았다.
- 기존 파이프라인 캐시 파일은 `PipelineCacheFingerprint::sdkVersion` 변경으로 안전하게 자동 무효화된다.

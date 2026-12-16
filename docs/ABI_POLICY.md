# Graphoryta ABI 및 바이너리 호환성 정책

## 1. ABI 버전 정의

- 매크로: `GRAPHORYTA_ABI_VERSION` (현재 `1`, `include/graphoryta/Backend.hpp`)
- 패키지 매니페스트: `share/Graphoryta/package.json`의 `abi_version` 필드에 기록
- CMake 패키지 버전 호환성: `SameMinorVersion` (`0.x` 개발 기간 동안 마이너 버전 단위 호환성 검증)

## 2. ABI 변경 원칙

1. `GraphicsSDK` (`namespace gfx`, `0.0.1`) → `Graphoryta` (`namespace graphoryta`, `0.1.0`) 전환은 **의도적 ABI 경계**이며, 기존 바이너리와의 드롭인 바이너리 호환을 보장하지 않는다.
2. `0.x` 마이너 버전(`v0.1.0` → `v0.2.0` → `v0.3.0`) 간에는 구조체 필드 추가나 가상 함수 확장이 발생할 수 있으므로 소비자는 동일 마이너 버전의 바이너리 패키지로 재빌드해야 한다.
3. 공개 헤더(`include/graphoryta/*.hpp`)는 표준 C++23 타입만 노출하며 OS·D3D12·Vulkan·Metal 헤더 및 ABI를 공개 경계로 누출하지 않는다.
4. Windows 바이너리 패키지는 Debug(`/MDd`, `GraphorytaCored.lib`, `/Z7`)와 Release(`/MD`, `GraphorytaCore.lib`)를 명확히 분리해 단일 prefix에 제공한다.

## 3. 향후 C ABI 경계 (`v0.10.0` 예정)

- `v0.10.0`에서 FFI(Nova, C#, Rust, Python)를 위한 Opaque Handle 기반 C ABI를 도입할 때, C++ 클래스·STL 컨테이너·템플릿·예외는 C ABI 경계에 노출하지 않는다.

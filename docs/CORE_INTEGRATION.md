# Axiontela 연동 분석 및 설계 (`CORE_INTEGRATION`)

## 1. 현황 확인 (2026-12-16)

로컬 참조 경로(`d:\source\CoreSDK`) 확인 결과, Axiontela는 현재 **`v0.1.0`** 태그까지 릴리스되어 있으며 `v0.3.0` 바이너리 패키지 및 공개 릴리스는 아직 존재하지 않는다.

## 2. Graphoryta v0.1.0 ~ v0.3.0 연동 결정

- **기본 정책**: `Graphoryta::Core`는 **완전 독립 정적 라이브러리**로 유지하며 Axiontela를 필수 의존성으로 추가하지 않는다.
- **공개 API 독립성**: `include/graphoryta/*.hpp`는 표준 C++23 타입만 사용하며 Axiontela 내부 타입이나 헤더를 노출하지 않는다.
- **미공개 버전 비생성 원칙**: 존재하지 않는 Axiontela `v0.3.0` URL, SHA-256, API를 임의로 작성하지 않는다.

## 3. 향후 선택적 어댑터 연동 후보 (`Graphoryta::AxiontelaAdapter`)

Axiontela `v0.3.0`가 공개되고 실제 전후 측정으로 이득이 확인되면 아래 영역에 한해 선택적 어댑터 모듈로 연동을 검토한다.

| Axiontela 후보 영역 | Graphoryta 적용 대상 | 비고 |
| --- | --- | --- |
| CPU Memory (`Arena`, `ScratchAllocator`, `Pool`, `std::pmr`) | `RenderGraph` 임시 컴파일 데이터, 셰이더 리플렉션/캐시 메타데이터 | **GPU VRAM 할당은 백엔드별 GPU Memory Manager가 담당** (CPU Allocator와 분리) |
| Collections (`SmallVector`, `FlatMap`, `SlotMap`, `RingBuffer`) | 리소스/디스크립터/파이프라인 레지스트리, Deferred Release 큐 | `Graphoryta::Core` 내부 구현 한정 |
| Threading/Task (`JobSystem`, `TaskGraph`, `parallelFor`) | `RenderGraph` 다중 배치 병렬 명령 기록, 병렬 셰이더 프리워밍 | 현재 `v0.3.0`에서는 표준 C++ `std::thread` + `CommandPool::bindRecordingThread()`로 독립 구현 |

## 4. SDK 책임 분리 경계

- `Graphoryta`는 `Axiontela` 외 상위 SDK(`Genesyra`, `Mathoryta`, `Thesoryta`, `Cytoryta`, `Dynamoryta`, `Sandbox`, `Nova` 등)에 역방향 의존성을 두지 않는다.

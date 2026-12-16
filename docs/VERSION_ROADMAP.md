# Graphoryta 버전별 로드맵 (`VERSION_ROADMAP`)

기존 `docs/ROADMAP_TASKS.json`의 Phase 0~12 작업 ID와 `v0.0.2`~`v0.0.10` 기능 계획을 보존하면서, Graphoryta 버전 체계에 연결해 관리한다.

## 1. 버전 매핑

| Graphoryta 버전 | 목표 범위 | 연결된 기존 `v0.0.x` / Phase 항목 |
| --- | --- | --- |
| `v0.0.1` (기준선) | GraphicsSDK 초기 개발 스냅샷 | Phase 0~3(Windows), Phase 8~12 Windows D3D12/Vulkan 구현 |
| `v0.1.0` | **Foundation & Migration**: 저장소·프로젝트·네임스페이스·헤더·CMake·패키지 이름 변경, 레거시 호환성 계층, Axiontela 연동 검토 | 기존 `v0.0.2`~`v0.0.5` RHI 기반 및 Phase 7 패키지 체계 승계 |
| `v0.2.0` | **GPU Resource & Shader Optimization**: `UploadRing` fast-path, `ReadbackPool`/`TransientResourcePool` O(1) 조회·중복검사·사이즈 버킷팅, `Device` 파이프라인 해시 LRU 캐시(64슬롯), `ShaderVariantCache` 해시 인덱스·병렬 프리워밍 | `v0.0.6` (UploadRing/Resource Pool/GPU Memory), Phase 5/6 최적화 |
| `v0.3.0` | **Parallel Graphics & RenderGraph**: `RenderGraph` 컴파일 최적화(정렬 이진 탐색, 컴파일 시간 측정), 다중 배치 병렬 명령 기록(`executeParallel`), CPU/GPU 오버랩 비동기 제출, 멀티코어 확장성 측정 | `v0.0.7`~`v0.0.10` (CommandPool/Parallel Recording/Multi Queue/RenderGraph/Presentation/UI) |
| `v0.4.0` ~ `v0.9.0` | Advanced Rendering, Compute & AI Interop, Video Graphics, Advanced Presentation, Advanced GPU Features, ARM64/Mobile | 후속 Phase 확장 항목 |
| `v0.10.0` | Native C ABI Interop (Opaque Handles, Nova/C#/Rust/Python FFI) | 신규 |
| `v1.0.0` | Stable Cross-Platform Release (물리 Linux GPU, 물리 Mac, 장시간 안정성 수용 포함) | `P2-ACC-01/02/04/05`, `P3-LNX-15`, `P3-WSI-08`, `P3-GATE-01~03`, Phase 4/5/7 최종 수용 |

## 2. 수용 원칙

- 실제 하드웨어에서 검증하지 못한 항목(Linux 물리 GPU `P3-LNX-15`, Linux 실화면 `P3-WSI-08`, 물리 Mac Metal, 장시간 GBV `P2-ACC-01` 등)은 `docs/ROADMAP_TASKS.json`에서 `todo` 상태를 그대로 유지한다.
- 이름 변경이나 버전 승격만으로 미완료 작업을 완료 처리하지 않는다.

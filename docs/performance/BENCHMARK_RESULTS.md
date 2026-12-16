# Graphoryta 성능 측정 결과 (`v0.1.0` → `v0.2.0` → `v0.3.0`)

과거 `GraphicsSDK v0.0.1` 원자료와 경쟁 SDK 비교 보고서는 기존 경로(`docs/BENCHMARK_REPORT.md`, `docs/BENCHMARK_SCORECARD.md`)에 그대로 보존한다. 이 문서는 Graphoryta 전환 이후 동일 조건에서 직접 실행·측정한 전후 결과만 기록한다.

## 1. 측정 환경

- OS: Windows x64 (Windows SDK 10.0.26100.0)
- Compiler: MSVC 19.44.35228.0 (`Release`, `/O2`)
- CPU/Pool/Cache Microbench Adapter: Microsoft Basic Render Driver (D3D12 WARP, 결정적 CPU 오버헤드 비교)
- GPU Parallel RenderGraph Hardware: NVIDIA GeForce GTX 1660 SUPER (Windows D3D12 / D3D12 Validation / Vulkan)

## 2. `v0.1.0` vs `v0.2.0` GPU 리소스·풀·파이프라인 캐시 최적화 (동일 조건 전후 비교)

실행 바이너리: `graphoryta_opt_bench_tests.exe` (`tests/GraphorytaOptimizationBenchTests.cpp`)

| 측정 항목 | `v0.1.0` (Before) | `v0.2.0` (After) | 변화 |
| --- | --- | --- | --- |
| `UploadRing` 8,000회 할당 (CPU) | `6.501 ms` | `0.180 ms` | **36.1x 가속** (활성 세그먼트 fast-path) |
| `ReadbackPool` 2,000회 acquire/recycle (CPU) | `5.275 ms` (`hits=2000`) | `2.392 ms` (`hits=2000`) | **2.21x 가속** (`unordered_set` O(1) 중복검사·빈 `inFlight` fence 생략) |
| `TransientResourcePool` 2,000회 acquire/recycle (CPU) | `5.965 ms` (`hits=2000`) | `2.132 ms` (`hits=2000`) | **2.80x 가속** (`unordered_set` O(1) 중복검사·주기적 sweep) |
| `Device` 파이프라인 캐시 64회 조회 (16종 변형) | `2.284 ms` (`hits=0/64`) | `0.133 ms` (`hits=64/64`) | **17.2x 가속** (해시 사전필터링 + `setGraphicsPipelineCacheCapacity(64)`) |
| `ShaderVariantCache` 10,000회 `find` (128종 변형) | `3.746 ms` | `2.707 ms` | **1.38x 가속** (정규화 키 FNV-1a 해시 인덱스 + 기정렬 fast-path) |

> 참고: 제품 Vulkan 백엔드의 기본 할당 정책(자원별 전용 할당)은 변경하지 않았다.

## 3. `v0.3.0` 병렬 RenderGraph 측정 (`graphoryta_parallel_rg_tests.exe`)

| 백엔드 / 어댑터 | `compile_ms` | 4-배치 순차 기록 (`workers=1`) | 4-배치 병렬 기록 (`workers=4`) | 검증 바이트 |
| --- | --- | --- | --- | --- |
| D3D12 — NVIDIA GeForce GTX 1660 SUPER | `0.008 ms` | `0.354 ms` | `0.916 ms` (스레드 생성 포함) | 20,480 B (100% 일치) |
| D3D12 Validation — NVIDIA GeForce GTX 1660 SUPER | `0.034 ms` | `0.176 ms` | `0.929 ms` (스레드 생성 포함) | 20,480 B (100% 일치) |
| D3D12 WARP — Microsoft Basic Render Driver | `0.012 ms` | `0.034 ms` | `1.003 ms` (스레드 생성 포함) | 20,480 B (100% 일치) |
| Vulkan — NVIDIA GeForce GTX 1660 SUPER | `0.007 ms` | `0.112 ms` | `1.197 ms` (스레드 생성 포함) | 20,480 B (100% 일치) |

> 해석: 단일 Copy 명령 1개 수준의 초소형 배치에서는 `std::thread` 생성 비용(~0.8ms)이 기록 자체 시간보다 크다. 따라서 `executeParallel()`은 단일 배치 그래프에서 자동으로 순차 폴백하며, 무거운 다중 패스/드로우콜 워크로드에서 워커 병렬 기록의 이득이 극대화된다. 향후 Axiontela `v0.3.0` JobSystem(지속 워커 풀) 연동 시 스레드 생성 비용 제거를 추가 측정할 예정이다.

## 4. 미측정 항목

- Linux 물리 GPU 성능: `null` (로컬 Linux 물리 GPU 환경 부재)
- 물리 macOS Metal 성능: `null` (로컬 물리 Mac 환경 부재)

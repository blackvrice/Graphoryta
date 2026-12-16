# Graphoryta Source Map

AI 에이전트와 개발자가 전체 저장소를 반복 탐색하지 않고 핵심 파일에 바로 접근할 수 있도록 주요 모듈과 문서를 연결한다.

## 1. 공개 헤더 (`include/`)

| 경로 | 역할 |
| --- | --- |
| `include/graphoryta/graphoryta.hpp` | 공식 통합 진입 헤더 (`Backend.hpp` + `Device.hpp`) |
| `include/graphoryta/Backend.hpp` | 버전/ABI 매크로(`GRAPHORYTA_VERSION_*`, `GRAPHORYTA_ABI_VERSION`), `backendCompiled`, `enumerateAdapters`, `buildFingerprint` |
| `include/graphoryta/Types.hpp` | 핵심 값 타입·열거형, 단일 `namespace gfx = graphoryta;` 호환 별칭 |
| `include/graphoryta/Resources.hpp` | `Buffer`, `Texture`, `TextureView`, `MemoryHeap`, `UploadRing`, `ReadbackPool`, `TransientResourcePool`, `TimelineFence` |
| `include/graphoryta/Bindings.hpp` | `BindingLayout`, `StaticSampler`, `PushConstantRange`, `ResourceBindings` |
| `include/graphoryta/Shader.hpp` | `ShaderBinary`, `compileHlsl`, `compileHlslDxil`, `reflectSpirv` |
| `include/graphoryta/Pipeline.hpp` | `GraphicsPipelineDesc`, `ComputePipelineDesc`, `MeshPipelineDesc`, `Pipeline` |
| `include/graphoryta/RenderPass.hpp` | `RenderPassDesc`, `ColorAttachment`, `DepthAttachment`, `DepthState`, `StencilState` |
| `include/graphoryta/CommandList.hpp` | `CommandList` 명령 기록 인터페이스 |
| `include/graphoryta/CommandQueue.hpp` | `CommandQueue`, `CommandPool` (`bindRecordingThread`) |
| `include/graphoryta/Surface.hpp` / `SwapChain.hpp` | WSI, HDR, Multi-Surface, Dirty Region, Frame Pacing |
| `include/graphoryta/Device.hpp` | `Device`, `RenderGraph`, `ShaderVariantCache`, `createDevice` |
| `include/graphics/*.hpp` | 레거시 `GraphicsSDK` 최소 포워딩 헤더 (13개) |

## 2. 구현 소스 (`src/`)

| 경로 | 역할 |
| --- | --- |
| `src/foundation/Backend.cpp` | `UploadRing`, `ReadbackPool`, `TransientResourcePool`, `Device` 파이프라인 캐시/프로파일링/진단/영속 캐시(`GFXPC001`), `ShaderVariantCache`, `RenderGraph`, 장치 생성 진입점 |
| `src/foundation/{Bindings,RenderPass,VertexInput}.cpp` | 이식 가능한 바인딩/렌더패스/정점 입력 검증 |
| `src/shader/Shader.cpp` | HLSL(FXC/DXC) 컴파일 및 SPIR-V 리플렉션 |
| `src/backends/d3d12/{D3D12.cpp,FenceWait.hpp}` | Windows D3D12 백엔드 |
| `src/backends/vulkan/{Vulkan.cpp,Presentation.hpp,Creation.hpp,Spirv.hpp,Timestamp.hpp,VulkanValidation.hpp,Xcb.hpp}` | Windows/Linux Vulkan 백엔드 |
| `src/backends/metal/{Metal.cpp,MetalGraphics.hpp,MetalPresentation.hpp}` | macOS Metal 백엔드 |

## 3. 빌드·패키징·소비자 검증

| 경로 | 역할 |
| --- | --- |
| `CMakeLists.txt`, `CMakePresets.json` | 빌드·테스트·설치 규칙 (`GRAPHORYTA_*` + 레거시 `GFX_*` 호환) |
| `cmake/GraphorytaConfig.cmake.in`, `cmake/GraphorytaDependency.cmake` | 신규 `find_package(Graphoryta)` 패키지 설정 |
| `cmake/GraphicsSDKConfig.cmake.in` | 레거시 `find_package(GraphicsSDK)` 위임 호환 계층 |
| `tests/GraphorytaCompatTests.cpp` | 네임스페이스·헤더·버전 매크로 호환성 회귀 테스트 |
| `tests/consumer_graphoryta/` | 신규 단독 소비자 + `Graphoryta::Core`/`GraphicsSDK::Core` 동시 링크 소비자 |
| `tests/consumer/` | 기존 레거시 `GraphicsSDK::Core` 소비자 |
| `tools/windows_combined_package.py` | Windows x64 D3D12+Vulkan Debug+Release 통합 바이너리 패키지 빌더 |

## 4. 핵심 문서 (`docs/`)

- 지침·인수인계: `AGENTS.md`, `docs/AI_HANDOFF.md`, `docs/AI_WORK_LOG.md`
- 로드맵 원본: `docs/ROADMAP_TASKS.json`, `docs/ROADMAP.md`, `docs/VERSION_ROADMAP.md`
- 마이그레이션·정책: `docs/RENAMING_MIGRATION.md`, `docs/ABI_POLICY.md`, `docs/CORE_INTEGRATION.md`
- API·설계: `docs/PUBLIC_API.md`, `docs/ARCHITECTURE.md`, `docs/RHI_DESIGN.md`
- 성능·벤치마크: `docs/BENCHMARK_REPORT.md`, `docs/BENCHMARK_SCORECARD.md`, `docs/OPTIMIZATION_LOG.md`

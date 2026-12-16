# Graphoryta 스레딩 및 병렬 명령 기록 계약 (`THREADING`)

## 1. 기본 스레드 모델

1. **Creating Thread 기본 계약 (`DeviceDesc::allowConcurrentResourceCreation == false`)**:
   - `Device`, `CommandQueue`, `CommandList`, `SwapChain`의 기본 호출은 장치를 생성한 스레드에서 수행한다.
   - 타 스레드 호출은 `ErrorCode::InvalidState`로 결정적으로 거부된다.
2. **Opt-in 동시 리소스·파이프라인 생성 (`allowConcurrentResourceCreation == true`)**:
   - 워커 스레드에서 `createBuffer`, `createTexture`, `createGraphicsPipeline`, `createComputePipeline`을 안전하게 동시 호출할 수 있다.
3. **병렬 명령 기록 (`CommandPool::bindRecordingThread()`)**:
   - 생성 스레드에서 `Device::createCommandPool()`로 워커별 `CommandPool`과 `CommandList`를 생성·리셋한다.
   - 각 워커 스레드는 자기 전용 `CommandPool`에 `bindRecordingThread()`를 호출한 뒤 독립적으로 `CommandList`를 기록한다.
   - **금지**: 하나의 `CommandList` 또는 `CommandPool`을 여러 스레드에서 동시에 수정하지 않는다.
   - 기록 완료 후 생성 스레드에서 `CommandQueue::submit()`으로 일괄 제출한다.

## 2. `RenderGraph::executeParallel()` Wave 스케줄링 (`v0.3.0`)

- `RenderGraph::executeParallel(device, maxWorkers, transientPool)`은 컴파일된 배치들을 **리소스(`physicalSlot`) 및 타임라인 의존성이 겹치지 않는 Wave**로 분할한다.
- 같은 Wave 내 독립 배치가 2개 이상이고 `maxWorkers != 1`이면 `CommandPool::bindRecordingThread()`를 사용해 워커 스레드에서 병렬로 기록한 뒤, 생성 스레드로 affinity를 복원하고 결정적 순서로 일괄 제출한다.
- 단일 배치이거나 `maxWorkers == 1`이면 스레드 생성 없이 자동으로 순차 경로를 사용한다.
- 의존 Wave는 선행 Wave 제출 완료 후 기록하므로 백엔드 shadow-state 버전 계약을 항상 보존한다.

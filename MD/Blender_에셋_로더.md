# Blender 에셋과 스켈레탈 애니메이션 로더

2026-10-25. 현재 월드의 Actor / Scene_graph / 등각 투영 Renderer를 사용하는 런타임 로더다.
`assets/embers_lowpoly_v1/README.md`, 메시·파트·재질·외형 JSON과 기존 월드 MD를 기준으로 작성했다.
작업 중 추가된 `embers_rigged_v2`의 실제 NPC 카탈로그와 참조 애니메이션 GLB도 연결했다.
원본 `.blend`와 기존 팩의 메타데이터·GLB는 편집하지 않는다.

빌드·게임 실행·자동 테스트·화면 확인·성능 실측은 수행하지 않았다.
소스, 프로젝트 XML, 에셋의 JSON 선언과 본 기본 변환을 정적으로 확인한 상태다.

## 사용 순서

1. 사용자가 Visual Studio에서 기존 SimpleGame 프로젝트를 빌드한다. 새 CPP는 프로젝트에 등록되어 있다.
2. 빌드 후 `assets` 아래 GLB와 JSON이 실행 파일 옆 `assets`로 복사된다.
   Blender 원본과 미리보기 이미지는 런타임에 필요하지 않아 복사하지 않는다.
3. 게임을 실행한다. 콘솔의 `[Assets] pack`, `catalog`, `loaded`를 확인한다.
4. NPC·플레이어, 개인 주택, 나무·바위·모닥불, 작물·창고 자루·직업 거점이 에셋을 사용한다.
   없는 모델이나 로드 실패는 기존 절차적 표현으로 돌아간다.

기본 탐색은 실행 파일 위치부터 상위 7단계, 이후 현재 작업 폴더부터 상위 7단계에서
`assets` 폴더를 찾는다. 실행 파일 옆 사본이 있으면 그 사본을 먼저 사용한다.

제작 중인 원본 폴더를 직접 사용하려면 Visual Studio의 디버깅 환경에 다음 값을 넣는다.

```text
BASEGAMES_ASSET_ROOT=C:\Users\USER\Desktop\BaseProject_SE\assets
```

또는 PowerShell에서 해당 실행 파일을 시작하기 전에 같은 프로세스 환경을 설정한다.

```powershell
$env:BASEGAMES_ASSET_ROOT = 'C:\Users\USER\Desktop\BaseProject_SE\assets'
```

환경변수는 `assets` 자체를 가리킨다. 기본 동작에서 소스 에셋을 수정했다면 다시 빌드해 복사한다.
원본 경로를 지정했다면 수정 후 게임을 재시작하면 된다. 실행 중 자동 재로딩은 제공하지 않는다.
모델 내용 해시가 캐시 키에 들어가므로 변경된 GLB 때문에 기존 캐시 전체를 지울 필요는 없다.

## 폴더와 등록 규칙

`metadata/mesh_catalog.json`이 있는 팩은 자동 발견한다. 다음 핵심 정보를 유지한다.

```json
{
  "schema_version": 1,
  "pack_id": "my_pack",
  "units": "meters",
  "glb_up": "+Y",
  "glb_forward": "+Z",
  "meshes": [
    { "mesh_name": "MOB_Wolf_01", "file": "mobs/MOB_Wolf_01.glb" }
  ]
}
```

메시 참조의 정식 ID는 `pack_id/mesh_name`이다. 경로는 팩 안의 상대 경로만 허용한다.
이름이 유일하면 `mesh_name`만으로도 조회할 수 있지만 팩 사이 이름이 겹치면 정식 ID를 쓴다.
파일 열거 순서와 GLB 노드·재질 배열 순서는 외형·저장용 ID가 아니다.
기존 파트 인덱스는 슬롯별로 보존하고 새 파트는 뒤에 추가한다.

월드의 역할과 모델을 연결하는 파일은 `assets/runtime_bindings.json`이다.
예를 들어 `prop.tree` 목록에 모델을 추가하면 기존 나무 배치의 변형으로 선택된다.
`enemy.normal`, `enemy.boss`는 현재 빈 목록이며, 몹이 추가되면 정식 ID를 넣는다.
카탈로그 등록은 모델을 사용 가능하게 하는 과정이다. 새 종류의 게임 오브젝트를 자동 생성하지는 않는다.

현재 리깅 팩의 `npc_mesh_catalog.json`은 일반 팩 카탈로그와 달리 pack_id·스키마·축 선언이 없다.
원본을 변경하지 않고 `additional_catalogs`에서 이 파일을 명시적으로 등록한다.
이 경로로 등록한 카탈로그는 미터 / GLB +Y 위 / +Z 앞 규약을 따른다.
새 표준 팩은 위의 완전한 카탈로그를 쓰는 것을 권장한다.

## NPC 외형

- `npc_part_indices.json`의 7개 메시 슬롯과 3개 팔레트를 사용한다.
- accessory 0은 아무 메시도 그리지 않는다. 빈 파일을 찾지 않는다.
- 프리셋은 `(생성 당시 마을, NPC 이름)`으로 찾는다. 예전 runtime ID 스냅샷으로 연결하지 않는다.
- 프리셋이 없는 주민은 ID를 시드로 한 결정적 외형을 선택하고 직업에 맞는 의복·소품을 고른다.
- 선택한 외형은 NPC 객체에 보관한다. 이주하거나 이장이 되어도 외형을 다시 뽑지 않는다.
- `character_pack`으로 선호 팩을 정한다. 현재는 `embers_rigged_v2`이며 없으면 등록된 다른 팩을 사용한다.
- `MAT_Skin`, `MAT_Hair`, `MAT_Cloth`만 메타데이터의 팔레트로 교체한다.
  금속·가죽 등 다른 재질은 유지한다. 두상과 피부색은 독립 선택이다.

외형은 현재 세션의 NPC 데이터다. 게임 전체 저장·복구 기능이나 월드 간 외형 전송 프로토콜을
새로 구현한 것은 아니다. 추후 저장에는 pack ID와 슬롯 인덱스·외형 키를 함께 기록해야 한다.

## 스킨과 애니메이션

GLB 안의 노드 계층, TRS/행렬, JOINTS_0/WEIGHTS_0 및 선택적인 두 번째 세트를 읽는다.
정규화된 정수 가중치와 sparse float accessor를 디코딩하며 정점당 최대 8개 영향을 합산·정규화한다.
본 월드 행렬 × inverse bind matrix로 스키닝한 뒤 GLB 좌표를 등각 화면으로 투영한다.
스키닝 결과에 메시 노드 변환을 다시 곱하지 않는다.

translation / rotation / scale 키프레임의 STEP, LINEAR, CUBICSPLINE을 지원한다.
회전의 LINEAR는 최단 경로 quaternion slerp, CUBICSPLINE은 간격을 반영한 Hermite 보간 후 정규화한다.
클립 이름, 재생 시간, 반복 여부를 API에서 지정할 수 있다.

현재 v2 구성:

- `npc/parts/*.glb`: 24개 파트의 공유 본 계층과 스킨, 파일 자체에는 클립이 없다.
- `npc/NPC_Reference_Animated.glb`: 17개 클립을 가진 참조 모델이다.
- `animation_file`과 `clip_prefix: "NPC__"`로 같은 팩의 모든 파트에 참조 클립을 연결한다.
- 본 이름·부모 이름·기본 로컬 변환이 일치해야 연결한다. 노드 배열 순서를 비교하지 않는다.
- 주민은 실제 시뮬레이션 이동 여부에 따라 Idle/Walk, 플레이어는 Idle/Run을 선택한다.
- 단일 GLB에 메시와 클립을 함께 담는 방식도 지원한다.
  정확한 클립 이름 또는 유일한 `__Idle` / `__Walk` / `__Run` 접미사를 찾는다.

각 모듈의 원점·바인드 스켈레톤·프레임 시간은 같아야 한다. 새 리그에 대한 일반 리타게팅은 지원하지 않는다.
외부 참조 클립 연결은 동일한 스켈레톤 사이의 이름 매핑이다.
옷·머리카락·소품도 움직이는 본에 스킨하거나 자체 노드 애니메이션을 포함해야 같이 움직인다.

RootMotion·회전·점프 등의 나머지 클립은 로더로 재생 가능하지만 현재 조작에 연결하지 않았다.
NPC 이동과 충돌은 기존 시뮬레이션이 결정하므로 기본 이동에는 제자리 클립을 쓴다.
점프 입력·루트 모션의 이동 반영·상태 전이 블렌딩·IK·GPU 스키닝·이동 속도에 맞춘 보폭 보정은 후속 범위다.

## 렌더링과 제한

GLB +Y는 높이, +Z는 월드 −Y로 변환한다. 기준은 1m=1타일, 높이 1m=32픽셀이며 줌을 적용한다.
카탈로그 `bounds_m`은 Blender 좌표이므로 GLB 경계로 잘못 사용하지 않는다.
주택의 지면 크기는 기존 너비·깊이에 맞추며 문 방향은 기존 facing과 대응한다.
지도 생성·인구·직업 목표·경로·충돌·주택 소유권은 기존 월드 데이터가 계속 담당한다.
건물 모델은 외관 표현이며 새 실내·문 상호작용·정밀 메시 충돌을 생성하지 않는다.

색상은 glTF의 선형 값을 사용한다. 기존 sRGB 입력 셰이더와 맞도록 변환해 중복 감마 변환을 피한다.
emissive factor와 KHR_materials_emissive_strength를 합쳐 HDR/Bloom 경로로 전달한다.
emissive 재질은 주변 물체를 비추는 동적 광원을 자동 생성하지 않는다.
metallic/roughness는 데이터로 보관하되 현재 표시는 단순 평면 확산광이다. 완전한 PBR 렌더러는 아니다.

현재 팩에 맞춰 불투명·단색 재질·삼각형 메시를 지원한다.
텍스처, 알파 블렌드/마스크, vertex color, morph target, Draco/meshopt, glTF GPU instancing은
명확한 오류로 거절하고 기존 표현으로 돌아간다. `.blend`는 Blender에서 GLB로 내보내야 한다.
GLB는 BIN을 포함해야 하며 외부 버퍼·네트워크 URI는 읽지 않는다.

모듈 전체 삼각형을 함께 정렬하고 Actor 단위의 기존 painter order에 합친다.
실제 3D 깊이 버퍼를 사용하는 렌더러가 아니므로 교차하는 면·서로 관통하는 캐릭터와 건물의
모든 가림 관계를 정확하게 해결하지는 않는다.

## 공유와 성능 분석

GLB는 첫 조회 때 한 번 디코딩해 공유한다. 없는/깨진 파일도 세션 중 계속 재시도하지 않는다.
정적 모델은 GLB 내용 해시·외형·재질 메타데이터·방향·스케일을 키로 기존 CPU/GPU/디스크 캐시를 쓴다.
좌표·줌·NPC ID·현재 시간은 정적 지오메트리 키에 넣지 않는다. 방향은 8방향으로 제한한다.
애니메이션은 공유 원본 정점을 CPU에서 변형한 뒤 기존 삼각형 인스턴스 스트림에 전달한다.
포즈마다 GPU 메시나 `.bgmesh` 파일을 추가하지 않는다. 삼각형 수가 배치 한도를 넘으면 기존 한도 분할을 쓴다.

`Diagnostics/<세션>/events-*.log`:

- `asset_pack`, `asset_catalog`: 등록 파일·루트·팩 수.
- `asset_loaded`: 메시 ID, 삼각형 수, 스킨 유무, 클립 수, 내용 해시, 디코딩 시간.
- `asset_animation_binding`: 파트와 참조 리그의 호환 여부.
- `asset_pack_error`, `asset_load_error`, `asset_binding_missing`: 실패 원인과 대체 표현.

`frames-*.csv` 스키마 3에 다음 필드를 추가했다. 기존 분석 도구는 이전 스키마도 읽는다.

| 필드 | 의미 |
|---|---|
| asset_submissions | 프레임의 모델/캐릭터 제출 수 |
| animated_asset_submissions | 실제 클립을 찾은 제출 수 |
| asset_triangles | 제출한 원본 삼각형 수 |
| asset_draw_ms | 에셋 투영·정렬·캐시 접근·인스턴스 큐 삽입의 CPU 시간 합계 |

asset_draw_ms는 scene_traversal_ms에 포함된다. 두 값을 더해 총시간으로 계산하지 않는다.
GPU 시간·프레임 속도 개선을 실측한 값은 아니다.
모델당 노드 4,096개, 스킨당 본 512개, GLB 128MiB, 모델/합성 캐릭터 50,000 삼각형으로 제한한다.

## 사용자가 확인할 항목

1. 새 빌드에서 팩과 애니메이션 참조가 로드되고 에러가 없는지 확인한다.
2. NPC의 대기·이동, 플레이어의 달리기, 피부/머리/의복 팔레트, 모듈 가림을 본다.
3. 이름이 같은 두 마을의 인물과 이주한 주민의 외형이 안정적인지 확인한다.
4. 주택 앞 출입구·충돌 영역과 시각 모델, 작물 단계·거점·모닥불 Bloom을 비교한다.
5. 모델을 수정하고 재시작해 새 내용 해시가 로드되는지 확인한다.
6. 잘못된/누락된 GLB에서 한 번 오류가 기록되고 게임의 기존 표현이 남는지 확인한다.
7. 같은 지역 재방문 때 정적 cache miss가 반복되지 않는지, 애니메이션 중 disk_saves가 계속 증가하지 않는지 본다.
8. NPC가 많은 장소에서 asset_draw_ms, instance_upload_bytes, limit_flushes를 함께 비교한다.

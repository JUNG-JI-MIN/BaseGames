# 남겨진 불씨 — 리깅·키프레임 모델 팩 v2

2026-10-26. **모델링·리깅·스키닝·키프레임 애니메이션 전용 전달물**이다.
게임 코드, 빌드, 게임 실행, 런타임 적용은 하지 않았다. 기존 `embers_lowpoly_v1`은 보존했다.

![전체 모델](previews/rigged_cast_overview.png)

## 전달 내용

| 항목 | 구성 |
|---|---|
| NPC | 기존 논페이스·5등신 스타일, 공용 파트 24개, 공용 골격 26본 |
| 동물 | 늑대·곰·멧돼지·여우·사슴·토끼·들염소, 종별 골격 22본 |
| 애니메이션 | 골격당 17클립, 총 136클립, 30fps 키프레임 |
| 파일 | 편집용 `.blend` 8개, 적용용 `.glb` 32개 |
| 미리보기 | 모델별 걷기·달리기·점프·좌우 회전 GIF, 총 32개 |
| 데이터 | 메시·파트·골격·클립·접지 이벤트·전환 권장값·검사 결과 |

동물 분류는 외형·콘텐츠 분류용이다. 공격성이나 AI 행동을 구현하지 않았다.
늑대·곰·멧돼지는 위험 동물, 여우는 소형 포식 동물, 사슴·토끼·들염소는 초식동물로 구성했다.
NPC에는 눈·코·입·눈썹이 없다. 동물도 눈이나 입 선을 그리지 않고 귀·주둥이 윤곽·뿔·꼬리로 구별한다.

## 먼저 열 파일

- [NPC 원본](source/NPC_Rigged_Library.blend): 공용 골격, 24개 스킨 파트, 조합 예시, 전체 NPC 액션.
- [NPC 애니메이션 GLB](npc/NPC_Reference_Animated.glb): 공용 골격과 17클립이 들어 있는 조합 예시.
- [동물 목록](metadata/mob_catalog.json): 종별 원본·GLB 경로, 메시 이름, 골격, 동작 시간과 속도.
- [NPC 파트 인덱스](metadata/npc_part_indices.json): 기존 슬롯과 인덱스를 유지한 리깅용 자료.
- [NPC 외형 예시](metadata/npc_appearance_presets.json): 기존 30명 자료를 보존했다. 현재 게임 주민 목록을 자동 갱신하거나 연결하지 않았다.

NPC 파트 파일은 `npc/parts/`에, 동물별 애니메이션 파일은 `mobs/`에 있다.
원본은 `source/`, 미리보기는 `previews/`, 적용 자료는 `metadata/`에 있다.
환경 모델은 기존 `../embers_lowpoly_v1/environment/`를 계속 사용한다.

## 몹 7종과 미리보기

| 고정 종 인덱스 | 모델 | 분류 | 원본 | GLB | 걷기 | 달리기 | 점프 | 좌우 회전 |
|---|---|---|---|---|---|---|---|---|
| 0 | 늑대 / Wolf | 위험 동물 | [원본](source/MOB_Wolf_Rigged.blend) | [GLB](mobs/MOB_Wolf_Animated.glb) | [GIF](previews/MOB_Wolf_Walk.gif) | [GIF](previews/MOB_Wolf_Run.gif) | [GIF](previews/MOB_Wolf_Jump.gif) | [GIF](previews/MOB_Wolf_Turn.gif) |
| 1 | 곰 / Bear | 위험 동물 | [원본](source/MOB_Bear_Rigged.blend) | [GLB](mobs/MOB_Bear_Animated.glb) | [GIF](previews/MOB_Bear_Walk.gif) | [GIF](previews/MOB_Bear_Run.gif) | [GIF](previews/MOB_Bear_Jump.gif) | [GIF](previews/MOB_Bear_Turn.gif) |
| 2 | 멧돼지 / Boar | 위험 동물 | [원본](source/MOB_Boar_Rigged.blend) | [GLB](mobs/MOB_Boar_Animated.glb) | [GIF](previews/MOB_Boar_Walk.gif) | [GIF](previews/MOB_Boar_Run.gif) | [GIF](previews/MOB_Boar_Jump.gif) | [GIF](previews/MOB_Boar_Turn.gif) |
| 3 | 여우 / Fox | 소형 포식 동물 | [원본](source/MOB_Fox_Rigged.blend) | [GLB](mobs/MOB_Fox_Animated.glb) | [GIF](previews/MOB_Fox_Walk.gif) | [GIF](previews/MOB_Fox_Run.gif) | [GIF](previews/MOB_Fox_Jump.gif) | [GIF](previews/MOB_Fox_Turn.gif) |
| 4 | 사슴 / Deer | 초식동물 | [원본](source/MOB_Deer_Rigged.blend) | [GLB](mobs/MOB_Deer_Animated.glb) | [GIF](previews/MOB_Deer_Walk.gif) | [GIF](previews/MOB_Deer_Run.gif) | [GIF](previews/MOB_Deer_Jump.gif) | [GIF](previews/MOB_Deer_Turn.gif) |
| 5 | 토끼 / Rabbit | 초식동물 | [원본](source/MOB_Rabbit_Rigged.blend) | [GLB](mobs/MOB_Rabbit_Animated.glb) | [GIF](previews/MOB_Rabbit_Walk.gif) | [GIF](previews/MOB_Rabbit_Run.gif) | [GIF](previews/MOB_Rabbit_Jump.gif) | [GIF](previews/MOB_Rabbit_Turn.gif) |
| 6 | 들염소 / Goat | 초식동물 | [원본](source/MOB_Goat_Rigged.blend) | [GLB](mobs/MOB_Goat_Animated.glb) | [GIF](previews/MOB_Goat_Walk.gif) | [GIF](previews/MOB_Goat_Run.gif) | [GIF](previews/MOB_Goat_Jump.gif) | [GIF](previews/MOB_Goat_Turn.gif) |

NPC: [걷기](previews/NPC_Walk.gif) · [달리기](previews/NPC_Run.gif) · [점프](previews/NPC_Jump.gif) · [좌우 회전](previews/NPC_Turn.gif).
의상 조합 확인: [걷기](previews/npc_outfits_walk.png) · [달리기](previews/npc_outfits_run.png) · [점프](previews/npc_outfits_jump.png).

## 골격과 변형

NPC의 상체·다리·팔·발·발가락에 키프레임이 있으며, 목·머리·망토·머리카락 보조 본을 포함한다.
좌우 팔은 다리와 반대 방향으로 움직이고, 무릎은 앞쪽으로 접힌다.
장화와 각반의 윗부분은 정강이를, 밑부분은 발과 발가락을 따라 변형된다.
몸체의 옷 안쪽 면은 기본 표시에서 제거해 피부가 의상을 뚫고 나오지 않도록 했다.
전체 몸체는 원본의 `AUTHORING_ONLY__full_skin_reference` 컬렉션에 보존했다.

4족 동물은 앞다리 팔꿈치와 뒷다리 무릎의 굽힘 방향을 나눴다.
걷기는 네 발을 차례로 디디고, 빠른 보행은 앞·뒷다리의 순차 도약과 체중 이동을 사용한다.
토끼의 느린 이동과 달리기는 뒷다리 추진과 앞발 착지를 강조한 별도 보행 주기다.
종별 크기·보폭·주기·발 들림 높이는 서로 다르다.

모든 동작은 위치·쿼터니언 회전 키프레임으로 저장했다. 런타임 IK, 제약, 드라이버에 의존하지 않는다.
IK는 제작 중 발 목표를 계산하는 데만 사용했고 결과를 30fps FK 키프레임으로 베이크했다.
버텍스당 영향 본은 최대 4개이며 가중치는 정규화했다.
천·털 물리 시뮬레이션은 포함하지 않는다. 접지 검사는 평지 기준이며 경사면 대응은 적용 작업의 범위다.

## 공통 클립 인덱스

실제 이름은 NPC의 경우 `NPC__`, 몹은 `MOB_Wolf__` 같은 종별 접두사가 붙는다.
내보낸 GLB 애니메이션 배열은 이름순으로 바뀔 수 있으므로, 저장용 ID는 아래 인덱스와 이름으로 대응한다.

| 인덱스 | 접미사 | 반복 | 이동 |
|---|---|---|---|
| 0 | `Idle` | 반복 | 제자리 호흡·대기 |
| 1 | `Walk` | 반복 | 제자리 걷기 |
| 2 | `Run` | 반복 | 제자리 달리기 |
| 3 | `Walk_RootMotion` | 반복 | 이동이 들어 있는 걷기 |
| 4 | `Run_RootMotion` | 반복 | 이동이 들어 있는 달리기 |
| 5 | `Jump` | 단발 | 준비·도약·공중·착지 전체, 전방 이동 포함 |
| 6 | `Jump_Start` | 단발 | 점프 준비와 밀어내기 |
| 7 | `Jump_Air` | 반복 | 공중 자세 유지 |
| 8 | `Jump_Land` | 단발 | 착지와 체중 흡수 |
| 9 | `Turn_Left_45` | 단발 | 제자리 왼쪽 45도 |
| 10 | `Turn_Right_45` | 단발 | 제자리 오른쪽 45도 |
| 11 | `Turn_Left_90` | 단발 | 제자리 왼쪽 90도 |
| 12 | `Turn_Right_90` | 단발 | 제자리 오른쪽 90도 |
| 13 | `Walk_Turn_Left` | 단발 | 두 걸음 주기에 걸쳐 왼쪽 45도 곡선 이동 |
| 14 | `Walk_Turn_Right` | 단발 | 두 걸음 주기에 걸쳐 오른쪽 45도 곡선 이동 |
| 15 | `Run_Turn_Left` | 단발 | 두 달리기 주기에 걸쳐 왼쪽 45도 곡선 이동 |
| 16 | `Run_Turn_Right` | 단발 | 두 달리기 주기에 걸쳐 오른쪽 45도 곡선 이동 |

루트 모션 반복 클립은 루트의 누적 위치가 시작점으로 돌아오지 않는다.
적용 시 루트의 프레임 간 이동량을 소비하고 클립을 반복해야 한다.
반복 종료 때 루트를 단순 초기화하면 캐릭터가 뒤로 튄다.
`Walk`·`Run`은 캐릭터 이동을 별도로 처리할 때 사용하며, `reference_speed_mps`와 속도를 맞춰야 접지가 유지된다.

`Jump`는 완성된 전체 점프다. 게임에서 수직 물리 이동을 따로 처리한다면 `Jump_Start`·`Jump_Air`·`Jump_Land`를 사용하고
전체 점프의 루트 높이를 중복 적용하지 않는다. 이 선택과 실제 애니메이션 상태 전환은 다른 구현 작업에서 처리한다.

## 방향 전환과 보간 자료

- [클립별 시간·속도·회전량](metadata/npc_animation_clips.json), [몹별 클립](metadata/mob_catalog.json).
- [권장 전환과 루트 모션 기준](metadata/animation_blending.json).
- [발의 접지·들림 프레임](metadata/foot_contact_events.json).
- [골격 이름과 부모 관계](metadata/skeleton_manifest.json).

작은 방향 변화에는 45도 클립, 큰 변화에는 90도 클립을 사용한다.
이동 중에는 `Walk_Turn_*`·`Run_Turn_*`로 진입해 발 주기를 유지하는 방식으로 조합할 수 있다.
권장 크로스페이드 값은 대략 0.10~0.18초이며 `animation_blending.json`에 구간별 값을 기록했다.
발 주기 동기화는 같은 발의 접지 이벤트를 기준으로 한다. 특히 4족의 걷기와 달리기는 발 순서가 다르므로
단순히 클립의 정규화 시간만 같게 맞추지 말고 `foot_contact_events.json`을 참고한다.
이 자료는 전환 설계값이고, 게임의 보간 코드나 상태 머신을 구현한 것은 아니다.
회전 미리보기 GIF는 왼쪽 회전과 오른쪽 회전을 연결해 반복 재생한다. 원본 클립은 각각 독립된 단발 액션이다.

## 다른 작업에서 NPC 파트를 적용하는 순서

1. 공용 골격과 액션을 `NPC_Reference_Animated.glb`에서 한 번 읽는다.
2. `npc_part_indices.json`에서 각 슬롯의 선택 메시를 찾는다. 파트 파일에 같은 골격이 포함되어 있지만,
   NPC마다 골격 하나를 사용하고 본 이름과 바인드 행렬로 재연결한다.
3. `MAT_Skin`, `MAT_Hair`, `MAT_Cloth`를 선택한 팔레트 재질로 재지정한다.
   사용하지 않은 팔레트는 개별 GLB에 없으므로 `material_library.json` 또는 Blender 원본의 재질을 사용한다.
4. NPC별 파트·색상 인덱스를 저장한다. GLB 노드 배열 순서나 실행 중 NPC 번호를 영구 ID로 사용하지 않는다.
5. 이름으로 액션을 선택하고 루트 모션·전환 설계값을 적용한다.

이전 파트 인덱스와 메시 이름은 유지했다. 종 인덱스와 클립 인덱스는 뒤에 추가하는 방식으로 확장한다.
NPC용 몸체는 옷을 입는 조합을 전제로 노출 피부만 내보내며, 옷 없이 전체 몸을 사용할 때는 원본의 전체 몸체를 사용한다.

## 좌표·스케일

- 단위 미터, 모든 원형은 발밑 기준 원점. NPC 기준 신장 1.70m, 5등신 규격을 유지한다.
- Blender +Z 위, -Y 앞. GLB +Y 위, +Z 앞. 변환은 `(x,y,z) → (x,z,-y)`.
- 루트 모션은 `root` 본의 **전역 변환 델타**로 추출한다. 로컬 회전 채널의 한 성분만 읽지 않는다.
- 동물은 종별 실제 제작 배율을 유지했다. 전체 모델 표는 보기 편하도록 개별 배율로 렌더링했다.
- 원본에서 Action Editor의 `NPC__Walk`, `MOB_Deer__Run` 등 이름으로 액션을 선택할 수 있다.
- 충돌체·게임용 공격 판정·AI·실시간 경사면 IK는 포함하지 않는다.

## 확인한 내용

- [Blender 동작 검사](metadata/rig_motion_validation.json): 8개 골격, 136개 클립의 실제 본 행렬, 발 접지,
  반복 경계와 변형된 메시의 지면 위치를 검사했다. 버텍스 가중치와 런타임 제약 유무도 확인했다.
- [GLB 검사](metadata/glb_validation.json): 32개 GLB, 스킨·바인드 행렬·키프레임·클립 이름·길이·면·법선을 검사했다.
- [재가져오기 검사](metadata/glb_roundtrip_validation.json): 애니메이션 GLB 8개를 새 Blender 장면에 다시 가져와
  골격·메시·17개 액션이 유지되는지 확인했다.
- 동작 미리보기 32개를 제작했다. NPC와 동물의 주요 보행·점프 프레임,
  작업복·갑옷·긴 옷의 걷기·달리기·점프 자세를 육안으로 확인했다.

검사 통과는 전달 모델과 키프레임 자료에 대한 결과다. 실제 게임에서의 재생·블렌딩·충돌 처리는 아직 연결하지 않았다.

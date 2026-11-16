# World Snapshot v1

목적: 여러 출처의 게임 상태를 수신하고 출처/실행별 정체성을 보존한다.
실제 입력 예제는 example.json이며 유효성 검사 구현은 server.py의 validate다.
알 수 없는 추가 필드는 크기·깊이 제한 안에서 허용하되 집계에 사용하지 않는다.

## 메시지 봉투

| 필드 | 형식 | 의미 |
|---|---|---|
| schema_version | 정수 1 | 미지원 버전은 거절 |
| type | world.snapshot | 현재 지원하는 유일한 종류 |
| world_id | 문자열 ID | 월드 출처, 동시에 활성 세션 하나 |
| session_id | 문자열 ID | 프로세스 실행 ID, 재시작 시 교체 |
| sequence | 양의 정수 | 해당 세션에서 단조 증가, 최대 2^53−1 |
| sent_at_ms | 0 이상의 정수 | 발신 UTC Unix 밀리초, 정렬·연결 판정에는 사용하지 않음 |
| world | 객체 | 지형/시뮬레이션 메타데이터 |
| player | 객체 | 현재 플레이어의 상태 |
| villages | 배열 | 마을 전체 목록 |
| npcs | 배열 | 사망/치료/은퇴를 포함한 NPC 전체 목록 |
| monsters | 배열 | 현재 로딩된 몬스터 목록 |
| resources | 배열 | 자원/작업장 목록 |
| news | 문자열 배열 | 게임이 공개한 최근 소식, 최대 40개 |

모든 필드가 필수다. 빈 목록은 빈 배열로 보낸다.
ID는 숫자로 보내지 않는다. 영문·숫자·밑줄·하이픈·점 1~96자다.
게임 CLI의 world_id 길이는 64자까지다. 이름·직업·감정은 UTF-8 한국어를 사용할 수 있다.
각 개체 배열 안에서 ID는 유일해야 한다. NPC의 home_village_id는 같은 메시지의 마을 ID여야 한다.
이름은 식별자가 아니며 이름으로 중복 제거하지 않는다.
NaN/Infinity, 중복 JSON 키, 숫자 자리에 boolean, 잘못된 문자 인코딩은 거절한다.

## 상태 필드

world:

- seed: 문자열. 64비트 지형 시드의 정밀도 손실을 피한다.
- simulation_seconds: 0 이상 숫자.
- loaded_chunks: 0 이상 정수.
- monster_scope: 현재는 loaded_near_player만 지원.

player:

- id, name: 문자열.
- x, y, health, max_health: 숫자. max_health는 양수.
- alive: boolean.
- gold: 0 이상 정수.

villages의 각 요소:

- id, name: 문자열.
- x, y: 숫자.
- food, goods, treasury, alerts, food_price: 0 이상 정수.
- 선택: knowledge, maintenance는 0~100 숫자, repair_count는 0 이상 정수.

npcs의 각 요소:

- id, name, home_village_id, profession, goal, emotion: 문자열.
- 선택: profession_code 정수 0~5 (농부/상인/경비병/사냥꾼/학자/도적).
- 선택: goal_code 정수 0~17. 0~9는 휴식/경작/사냥/거래/연구/순찰/약탈/도주/신고/전달,
  10~14는 생산지 매입/시장 납품/주민 교육/주택 보수/전리품 손질·판매 대기,
  15는 편지·의뢰 운송, 16은 마을 이주, 17은 마을 간 원정.
  게임은 이 코드도 전송한다. 다른 시스템은 화면 표시 문자열보다 버전별 코드를 기준으로 해석한다.
- x, y, health, max_health: 숫자. max_health는 양수.
- alive, inherited, retired, essential: boolean.
- gold, food, goods: 0 이상 정수.
- hunger, fatigue, strength, intelligence, agility, insight: 0 이상 숫자.
- morality: −100~100 숫자.
- 선택: wood, stone, memory_count, life_event_count, relationship_count는 0 이상 정수.
- 선택: recovery_seconds는 0 이상 숫자.
- 선택: target_id, promise_target_id는 ID 또는 빈 문자열.
- 선택: learning은 힘/지능/민첩 순서의 0 이상 숫자 3개.
- 선택: personality는 aggression/empathy/greed/caution/loyalty/curiosity의 0 이상 숫자 객체.
- 선택: farm_id는 같은 메시지의 본인 소유 밭 ID 또는 빈 문자열.
- 선택: knowledge_cargo, unprocessed_goods는 0 이상 정수, returning_to_market은 boolean.

마을 간 활동 선택 필드:

- npc.regional_intent: 정수 0 없음, 1 교역, 2 식량 원조, 3 약탈 원정.
- npc.regional_stage: 정수 0 출발 준비, 1 방문 중, 2 귀환 중.
- npc.regional_food: 0 이상 정수. 개인 식량과 별도로 운반하는 화물이다.
- npc.regional_import: boolean. 교역 시 외지에서 매입해 자기 마을로 운반하는 활동인지 나타낸다.
- npc.regional_village_id: 방문 마을 ID 또는 빈 문자열.
- village.trade_visits, aid_deliveries, raids: 0 이상 정수. 교역 방문, 원조 전달, 약탈 침입 시도 누계.
- village.diplomacy: 최대 128개의 {village_id, relation, embargo_seconds}.
  relation은 -100~100, embargo_seconds는 교역 금지의 남은 시간(0 이상)이다.
- 최상위 regional_news: 마을 간 주요 사건 문자열 최대 8개. NPC 의사결정 정보와 별개인 관찰용 소식이다.

원정 화물은 regional_food를 함께 합산해야 식량을 빠짐없이 집계할 수 있다.
기존 v1 메시지는 이 필드를 모두 생략할 수 있다. 새 목표 17을 받으려면 서버를 재시작한다.

선택 배열 farms의 각 요소 (최대 2,000개):

- id, name, owner_id, home_village_id, phase: 문자열. owner_id는 NPC 또는 빈 문자열(이주 후 빈 밭)을 참조하고
  home_village_id는 소유자와 같은 마을을 참조한다. 한 NPC는 한 밭만 소유한다.
- x, y: 중심 좌표. chunk_x, chunk_y: 정수 청크 좌표. 현재 게임은 20×20타일 청크를 사용한다.
  world.chunk_size에 청크 한 변의 타일 수를 보낸다. 기존 메시지는 이 필드를 생략할 수 있다.
- phase_code: 0 터, 1 개간 완료, 2 파종, 3 성장, 4 수확 가능.
- growth, care: 0~1 숫자.
- stored_food, harvests: 0 이상 정수. capacity: 양의 정수.
  stored_food는 capacity 이하여야 한다.

farms 및 새 선택 필드를 생략한 기존 v1 메시지도 수신한다.

2026-11-03 지형·건축 선택 필드:

- villages.architecture_morality: -100~100. 주민 평균 40%, 이장 성향 60%를 반영한 건축 성향.
- villages.technology: 1 목책, 2 돌담, 3 성벽. 주민 평균 지능·마을 지식·유지 상태로 발전하며 하락하지 않는다.
- villages.boundary_radius: 중심 타일로부터 경계까지의 거리. 현재 18이며 동서남북에 5타일 문을 둔다.
- waterways: 최대 2,048개의 강 중심선 구간. 각 구간은 x1, y1, x2, y2, width를 가진다.
  현재 일곱 마을 지역(-144~160)의 근사 지도이며 실제 게임 지형은 타일 단위로 판정한다.
- bridges: 최대 4,096개의 통행 가능한 다리 타일 중심 좌표(x, y).

지도는 강을 파란색, 다리를 황갈색으로 표시하고 집 색은 건축 성향을 따른다.
새 선택 필드를 생략한 기존 메시지도 계속 수용한다.

다만 비어 있지 않은 npc.farm_id를 보내면 대응하는 farms 항목도 필요하다.
밭 창고 식량은 villages의 시장 재고에 합산하지 않는다.
소유자가 죽거나 은퇴해도 밭 ID와 재고는 해당 세션에서 유지된다.
새 목표 코드가 추가됐으므로 새 게임을 실행하기 전에 수신 서버를 재시작해야 한다.

monsters의 각 요소:

- id: 문자열.
- x, y, health, max_health: 숫자. max_health는 양수.
- alive, boss: boolean.

2026-10-26 선택 필드: species_index(0 이상 정수), species_id/name/model_id(문자열),
behavior(idle/wander/chase/flee), hostile(boolean). 동물 종과 현재 행동을 표현한다.
필드가 없는 기존 몬스터·보스 메시지도 수용한다. monsters는 비적대 야생동물도 포함하는 기존 목록이며
모니터의 몬스터 합계에는 이 동물들도 포함된다. 지도에서 비적대 동물은 녹색, 위협은 붉은색으로 표시한다.

resources의 각 요소:

- id, name: 문자열.
- x, y, stock, capacity: 숫자. stock은 0 이상, capacity는 양수.
- kind: 정수 0(밭), 1(사냥터), 2(유적).

health는 공격 직후 음수일 수 있다. 생존 수는 alive로 집계한다.
최대 체력, 자산 등 숫자 범위는 수신 검증에서 제한한다.
UI 체력 막대와 평균 비율은 0~100%로 표시 범위를 제한한다.

## 적용 순서

1. 크기·UTF-8·JSON·버전·필수 필드·ID 참조를 검사한다.
2. 최초 world_id이면 상태를 등록한다.
3. 같은 session_id이면 기존보다 큰 sequence만 허용한다. 번호가 건너뛰어도 전체 스냅샷이므로 허용한다.
4. 다른 session_id이면 이전 출처의 마지막 수신 후 10초가 지나야 교체한다.
5. 교체된 이전 세션은 최근 32개까지 거절 목록에 둔다.
6. 해당 월드의 개체 목록 전체를 교체한다. 이전에 있던 ID가 이번 배열에 없으면 관찰 상태에서도 제거한다.
7. 집계는 서버가 개체 목록에서 계산한다. 발신자가 추가한 totals를 신뢰해 사용하지 않는다.

다른 월드의 같은 NPC ID는 다른 인물로 유지한다.
같은 월드 ID의 두 게임이 동시에 보내면 한 세션은 409로 거절한다.
재시작 후 이전 세션이 만료되기를 기다리거나 별도 world_id를 지정한다.
10분 미수신 시 월드와 세션 이력을 제거한다. 서버 재시작도 이력을 초기화한다.
따라서 이 프로토타입의 순서 보호는 영구적인 이벤트 중복 방지 저장소가 아니다.

## 응답

| HTTP | 의미 |
|---|---|
| 202 | 전체 스냅샷 반영 |
| 400 | JSON, 인코딩, 필드, 크기 등 입력 오류 |
| 403 | 허용하지 않은 Host/Origin |
| 404 | 지원하지 않는 URL |
| 409 | 중복/역순, 활성 세션 충돌, 폐기 세션 |
| 429 | 월드 수용량 초과 |

GET /api/state:

- worlds: world_id, active, age_seconds, received_at_ms, snapshot, summary 배열.
- summary: npcs, alive_npcs, down_npcs, inherited_npcs, monsters, bosses, gold, villages.
- summary.villages: 원래 마을 값 + residents, living_residents, present_npcs,
  nearby_monsters, resident_gold, average_health_percent, farms, ripe_farms, farm_food.
- 생존 소속 주민이 없으면 average_health_percent는 null.
- server_time_ms, accepted, rejected, events, stale_seconds: 수신 상태 표시용.

실제 하나의 월드로 합치는 단계에서는 world.delta / entity.transfer / economy.transaction 같은
별도 명령·이벤트 프로토콜과 영속적 전역 ID, 권한, 충돌 정책을 설계해야 한다.
v1 snapshot을 그대로 게임 상태 덮어쓰기 명령으로 사용하지 않는다.

## 일곱 마을 확장 선택 필드 (2026-10-20)

기존 v1 필수 항목을 유지하며 아래 항목은 생략할 수 있다.
새 게임과 함께 수신 서버도 재시작한다.

- villages: radius(1~1024), character(문자열), leader_id(NPC ID 또는 빈 문자열),
  average_morality(-100~100), average_strength/intelligence/agility(0 이상 숫자).
  이장 ID는 해당 마을 소속 NPC를 참조한다. 평균은 게임의 살아 있는 비은퇴 주민 기준이며
  주기적으로 갱신된다. 서버가 매 스냅샷 집계하는 생존 주민 수와 갱신 시점이 다를 수 있다.
- npcs: house_id(소유 주택 ID 또는 빈 문자열), migration_village_id/assignment_village_id
  (존재하는 마을 ID 또는 빈 문자열), known_village_ids(알고 있는 마을 ID 배열).
- houses: 최대 2,000개. id, home_village_id, owner_id, reserved_for_id, x, y.
  소유자와 예약자는 NPC ID 또는 빈 문자열이다. 소유자의 마을이 일치해야 하고,
  한 사람이 여러 집을 소유하거나 입주 중인 집을 별도 예약할 수 없다.
- roads: 최대 512개. from_village_id, to_village_id는 서로 다른 실제 마을 ID.
- letters: 최대 256개. id, origin_village_id, destination_village_id, carrier_id,
  subject_id, kind(0 편지, 1 수배서, 2 사냥 지원), fee(보관 운임),
  delivered(boolean), created_seconds, expires_seconds, x, y.
  운반자는 NPC ID 또는 빈 문자열, 대상은 ID 또는 빈 문자열이다.
  출발/도착 마을은 달라야 하며 도착한 편지는 fee=0이다.
  x/y는 운반 중이면 운반자 좌표, 대기·분실·도착 상태면 현장 좌표다.

summary.villages에 houses, occupied_houses, migrating_residents를 추가한다.
마을 체류·주변 몬스터 집계는 radius를 사용하고 생략한 기존 메시지는 반경 6을 사용한다.
summary.gold는 플레이어+NPC+모든 마을 금고+letters.fee 합계다.
우편 접수 시 금고에서 빠진 운임을 누락하거나 두 번 집계하지 않는다.

## 절차적 배치·지도 선택 필드 (2026-10-20)

houses에 width/depth(1~8 정수), facing(0~3), style(0~5), shared_walls(0~15),
door_x/door_y(좌표)를 선택적으로 추가한다.
width/depth는 중심 x/y 주변의 실제 타일 점유 크기다. 생략하면 지도는 1×1을 사용한다.
facing과 shared_walls 비트 순서는 +x, +y, −x, −y다.

village_paths: 최대 4,096개 선택 배열.
각 항목은 home_village_id, x1, y1, x2, y2, width를 갖는다.
home_village_id는 마을을 참조하고 좌표는 숫자, width는 0.1~8 숫자다.
y1=y2이고 0≤x2−x1≤64인 가로 타일 구간만 받는다.
게임은 각 타일 중심 좌표와 width=1을 보내며 지도는 구간 양 끝에 반 타일을 포함한다.
구간 배열을 생략한 이전 v1 메시지도 계속 수신한다.

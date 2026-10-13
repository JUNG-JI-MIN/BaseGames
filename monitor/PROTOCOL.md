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

npcs의 각 요소:

- id, name, home_village_id, profession, goal, emotion: 문자열.
- 선택: profession_code 정수 0~5 (농부/상인/경비병/사냥꾼/학자/도적).
- 선택: goal_code 정수 0~9 (휴식/경작/사냥/거래/연구/순찰/약탈/도주/신고/전달).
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

monsters의 각 요소:

- id: 문자열.
- x, y, health, max_health: 숫자. max_health는 양수.
- alive, boss: boolean.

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
  nearby_monsters, resident_gold, average_health_percent.
- 생존 소속 주민이 없으면 average_health_percent는 null.
- server_time_ms, accepted, rejected, events, stale_seconds: 수신 상태 표시용.

실제 하나의 월드로 합치는 단계에서는 world.delta / entity.transfer / economy.transaction 같은
별도 명령·이벤트 프로토콜과 영속적 전역 ID, 권한, 충돌 정책을 설계해야 한다.
v1 snapshot을 그대로 게임 상태 덮어쓰기 명령으로 사용하지 않는다.

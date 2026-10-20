# 마을 생산·운반·직업 상호작용 분석 준비

기준 커밋: cdc05fd (dev2). 이번 작업은 아직 커밋하지 않은 변경이다.
사용자 요청에 따라 빌드·게임·서버·테스트 실행 및 실측은 수행하지 않았다.

## 변경 구조

- WorldVillage.cpp: 농부의 3×3 밭, 작물 성장, 현장 매입, 시장 납품, 교육, 보수.
- WorldVillageRendering.cpp: Actor/Scene_graph에 밭·창고·직업 거점 배치.
- 신규 메쉬는 밭 단계 5개, 창고 자루 수 4개, 시설 4개와 운반 자루 1개 키로 공유한다.
  기존 Renderer의 디스크 캐시와 배치 렌더링을 사용한다. 매 프레임 새 메쉬를 굽지 않는다.
- 지형 캐시 키에 생활 시스템 버전 및 청크별 밭/접근 구역 비트마스크를 포함한다.
  새 밭은 해당 청크만 무효화한다. 성장 단계 변화는 지형 청크를 재생성하지 않는다.
- 밭 성장은 월드 업데이트당 한 번, 현장 작업은 NPC 도착 후 5초 간격.
  화면 밖 NPC도 기존 1초 단위 시뮬레이션으로 동일한 자산 규칙을 따른다.
- JSON 전체 스냅샷에 farms 및 NPC/마을 선택 필드를 추가했다.
  기존 v1 메시지는 계속 수용하며 시장 식량과 밭 창고 식량은 별도 집계한다.

## 로그 해석

실행 파일 옆 Diagnostics의 해당 세션 events 로그에서 아래 이벤트를 연결한다.
모든 사건은 기존 순환 로그 용량 제한을 따른다.

| 흐름 | society/ 이벤트 | 확인할 상태 |
|---|---|---|
| 농사 | farm_plan, farm_create, farm_sow, farm_ripe, farm_harvest, farm_load, farm_help | owner, 좌표, 단계, 창고 |
| 거래 | producer_trade, carrier_trade, market_supply, supplier_retry, market_supply_refused | actor/target, 수량, 금액, 거래 위치 |
| 생활 | hunter_process, lesson, maintenance | 생산지와 마을 연결, 자재 소비 |
| 5초 상태 | farm_state, village_state, state | 재고, 수확 횟수, 지식, 시설, 연구 자료, 운반 여부 |
| 비용 | path, path_failure, path_collision, performance, economy | 방문 노드, CPU 시간, NPC 수, 전체 금화 |

`economy.conserved_gold`는 플레이어+NPC+마을 금고 합이다.
직업 거래·급료·약탈만 발생한 구간에서는 이 합이 보존되어야 한다.
몬스터 보상 등 별도 금화 생성 경로가 발생하면 그 구간과 구분해서 읽는다.
식량은 수확/공동 자원 작업으로 생성되고 식사로 소모되므로 총량 보존 대상으로 삼지 않는다.
거래 직전·직후 상태는 1초 JSON 스냅샷과 사건 로그를 함께 대조한다.
5초 주기 상태만으로는 사이에 발생한 모든 개별 거래를 재구성할 수 없다.

## 사용자가 확인할 비교 조건

동일 시드·해상도·줌·HDR·빌드 구성을 기록하고 초기 준비 구간을 제외한다.
잔등 시장 정지, 여섯 밭 순회, 화면 밖 마을 유지 구간을 각각 기록한다.
frames CSV의 FPS/프레임 시간/DrawCalls, 캐시 적중·생성 이벤트,
society/performance와 path의 CPU/방문 수를 함께 비교한다.

경로 탐색 및 전체 JSON 크기/직렬화 비용은 새 생산 동선과 밭 수에 따라 증가할 수 있다.
수신 화면은 현재 밭 전체를 표시하므로 수천 개 규모에는 페이지 구분이 필요하다.
초기 여섯 밭의 안정 구간 메쉬 생성이 반복되는지, 청크 재진입 시 캐시가 재사용되는지 확인한다.
실측 수치가 없으므로 FPS 개선 또는 성능 유지가 확인됐다고 해석하지 않는다.

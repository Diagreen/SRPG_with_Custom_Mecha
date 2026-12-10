# 확정 설계와 현재 구현의 차이

비교 기준은 `main`의 `52b57f9`, 확정 설계는 [DECISIONS.md](DECISIONS.md)다. 이 감사에서 확정 설계 요약 내부의 직접적인 모순은 확인되지 않았다. 3절의 열 규칙과 슬라이스의 열 데이터만 포함하는 규칙은 적용 범위가 다르다. 적 명령 단계는 생략 가능하며 첫 구현의 적은 자동 행동만 한다.

이관 프롬프트 9번의 조우전 맵 2장과 확정 설계 10절의 첫 구현 4장은 범위를 확인해야 한다. 2장을 검증용 하위 단계로 쓸 수 있는지, 첫 구현 게이트가 4장을 요구하는지 구분해야 한다. 원본 설계 네 편은 아직 저장소에 없다. 8슬롯의 정확한 구성, 청크 종류, M2~M4 및 3단계 게이트는 추정해서 확정하지 않는다.

근거 열의 `Private/`, `Public/` 경로는 `Source/MechaSRPG/` 기준이다. 비교는 소스와 추적 에셋에 근거하며, 코드·맵·테스트는 수정하지 않는다.

## 설계 규칙별 비교

### 3. 전투

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| 격자 없는 3D 전장 | 부분 일치 | `Private/Combat/CombatTurnManager.cpp::TryMoveUnit`, `Private/Combat/SquadBattle.cpp::TryPlayerMove` | 고쳐 쓴다 | 월드 좌표와 충돌 검사는 재사용 가능하다. 현재 입력은 일정 거리의 수평 이동이다. |
| 양측을 합쳐 최대 30기이며 방벽과 방어타워는 제외 | 미구현 | `Private/Combat/CombatTurnManager.cpp::StartCombat` | 고쳐 쓴다 | 로스터에서 중복과 유효하지 않은 유닛만 제외한다. 참가 유형과 30기 상한을 검증할 수 있도록 확장한다. |
| 아군 명령·자동, 적 명령(생략 가능)·자동으로 1턴 | 불일치 | `Private/Combat/CombatTurnManager.cpp::AdvanceTurn`, `Private/Combat/SquadBattle.cpp::EnterActiveTurn` | 버리고 새로 만든다 | 현재 활성 유닛 하나를 다음 로스터 항목으로 교대하며 진영 단계가 없다. |
| 전장 규모별 명령 자원 3~5, 미사용 50% 이월 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 유닛별 AP와 별도인 진영 자원과 턴 경계 처리다. |
| 명령 한 번에 1, 같은 턴 같은 유닛 재명령마다 이동 상한 절반 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 유닛별 명령 횟수와 감산을 진영 명령 단계에서 관리해야 한다. |
| 명령 받은 아군 직접 조작, 나머지 아군은 자동 청크 | 불일치 | `Private/Combat/SquadBattle.cpp::IsPlayerTurn`, `::SelectNextAlly` | 고쳐 쓴다 | 직접 조작 입력을 유지하고 조작 권한과 자동 행동 경로를 진영 단계에 맞춘다. |
| 아군 자동 행동 피해·내구 80%, 명중 제외, 적 보정 없음 | 미구현 | 해당 코드 없음 | 고쳐 쓴다 | 명령 여부에 따라 피해와 내구를 계산하도록 기존 전투 스탯 흐름을 확장한다. |
| 현재 적은 자동 행동만, 향후 보스·정예에만 명령 AI | 일치 | `Private/Combat/SquadBattle.cpp::EnterActiveTurn`, `::ExecuteEnemyTurn` | 그대로 둔다 | 소대전은 적 입력을 받지 않고 자동 실행한다. 보스·정예 예외는 향후 범위다. |
| 자동 처리 순서는 최대 AP, 반응 랭크, 배치 순서 | 불일치 | `Private/Combat/CombatTurnManager.cpp::AdvanceTurn`, `Public/Units/PilotDefinition.h` | 버리고 새로 만든다 | 로스터 순환에는 정렬 키와 진영별 대기열이 없다. |
| 자동 단계 고속 재생 | 미구현 | `Private/Combat/SquadBattle.cpp::EnterActiveTurn` | 고쳐 쓴다 | 적 AI의 0.35초 예약 실행은 고정 지연이다. 자동 단계 연출의 고속 재생을 별도로 다룬다. |
| AP 이동 전용, 무게·프레임·다리/발·스러스터로 산출, 0에서 정지 | 불일치 | `Private/Combat/CombatTurnManager.cpp::TryDirectAttack`, `::ReserveDirectReaction`, `::TryMoveUnit`, `Private/Units/CombatUnit.cpp::GetTurnActionPointBudget` | 고쳐 쓴다 | 이동 AP 및 충돌 처리를 재사용한다. 사격·예약 비용을 분리하고 기체 구성 기반 게이지와 이동 중 정지를 추가한다. |
| 사격은 AP 없이 무장별 턴간 횟수 제한, 반응 사격과 상한 분리 | 불일치 | `Public/Assembly/WeaponPartDefinition.h`, `Private/Combat/CombatTurnManager.cpp::TryDirectAttack` | 고쳐 쓴다 | 무장 데이터와 공격 판정을 유지하고 비용 모델을 사격 상태로 교체한다. |
| 무장별 재장전·발사 시간, 탄약과 열 | 미구현 | `Public/Assembly/WeaponPartDefinition.h` | 고쳐 쓴다 | 무장 통계의 AP·피해·사거리 데이터에 발사·재장전 시간과 탄약·열 필드를 추가할 수 있다. 열 규칙은 슬라이스 범위 밖이다. |
| 수동·자동 이동 도중 반응, 적 위협 사격과 아군 견제 | 부분 일치 | `Private/Combat/CombatTurnManager.cpp::TryMoveUnit`, `::ResolveDirectReactions`, `Private/Combat/SquadBattle.cpp::TryEnemyApproach` | 고쳐 쓴다 | 두 이동 경로 모두 반응 진입점이 있다. 현재는 이동 완료 뒤 예약만 검사한다. |
| 반응 사격은 사수별·행동별 상한, 시야 포착 순서, 제압으로 이동 게이지 감산 | 불일치 | `Private/Combat/CombatTurnManager.cpp::ReserveDirectReaction`, `::ResolveDirectReactions` | 고쳐 쓴다 | 지급 방식을 자동 발동으로 바꾸고 이동 중 포착 순서와 제압을 처리한다. 사격 유효성 검사는 재사용 가능하다. |
| 사거리 3D 구 범위 | 일치 | `Private/Combat/CombatTurnManager.cpp::CheckDirectAttackSpace` | 그대로 둔다 | 세 축의 거리 제곱을 사거리 제곱과 비교한다. |
| 직사 고저차 명중 저하 | 부분 일치 | `Private/Combat/CombatTurnManager.cpp::CalculateDirectHitChance`, `Private/Combat/SquadBattle.cpp::TryPlayerAttack` | 고쳐 쓴다 | 훈련에서 높은 표적에 대한 선택형 감점 커브가 있으며 소대전에 동일한 곡선 적용은 확인되지 않는다. |
| 직사 앙각 차단, 곡사는 통과, 고지 하향 사격 보정 | 미구현 | `Private/Combat/CombatTurnManager.cpp::CheckDirectAttackSpace`, `::CalculateDirectHitChance` | 고쳐 쓴다 | 직선 가시성과 상향 감점만 있다. 궤적 유형과 앙각·하향 보정이 필요하다. |
| 명중은 파일럿 기량·무기 보정·지형 보정 합성 | 부분 일치 | `Private/Combat/CombatTurnManager.cpp::DoesDirectAttackHit`, `Public/Units/PilotDefinition.h`, `Public/Assembly/WeaponPartDefinition.h` | 고쳐 쓴다 | 현재 기본 확률과 선택적 고저차 보정만 사용한다. 기존 판정기에 파일럿과 무기·지형 요인을 연결한다. |
| 센서 기반의 인식 범위와 무기 사거리 분리, 정찰·링크로 장거리 최대 사거리 | 미구현 | `Private/Combat/CombatTurnManager.cpp::CheckDirectAttackSpace`, `Public/Assembly/PartDefinition.h` | 버리고 새로 만든다 | 무기 사거리와 단일 가시성 트레이스만 존재한다. 인지 상태와 외부 표적 정보 흐름이 필요하다. |
| 지형 파괴는 배치된 물체의 사전 상태 전환, 자유 변형 없음 | 부분 일치 | `Private/Combat/DestructibleCover.cpp`, `Private/Combat/CombatTurnManager.cpp::TryDirectAttackCover` | 고쳐 쓴다 | 파괴 이벤트와 충돌 해제는 유용하다. 현재는 엄폐 오브젝트의 소실이며 전용 지형 전환 자산이 필요하다. |
| 엄폐·은폐는 슬라이스 이후 | 불일치 | `Private/Combat/DestructibleCover.cpp`, `Private/Combat/SquadBattle.cpp::TryPlayerAttackCover` | 고쳐 쓴다 | 데모에 사격 가시성을 막는 파괴형 엄폐물이 이미 있다. 기존 훈련 맵에서 격리하고 신규 슬라이스에서 제외한다. |
| 턴 제한 max(5, 적 수 절반 올림), 도달 시 철수와 부대 물자 50% 손실 | 미구현 | `Private/Combat/SquadBattle.cpp::CheckBattleResult`, `Private/Outpost/OutpostSortie.cpp` | 버리고 새로 만든다 | 유닛 전멸 판정과 보상 반입만 있으므로 턴 제한과 철수 결과가 필요하다. |
| 방어전은 지정 턴을 수비하면 승리, 지역별로 점령·전멸과 구분 | 부분 일치 | `Private/Combat/SquadBattle.cpp::CheckBattleResult` | 고쳐 쓴다 | 양측 전멸 판정이 있다. 임무별 승리 조건과 방어 목표를 추가한다. |
| 전투 1턴당 거점 1틱, 전투 중 거점 효율 50%, 실플레이 약 5분/턴 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 전투 단계 진행과 거점 시계·작업률의 공통 연결이 필요하다. |
| 양측 턴 종료 시 한 번에 100% 보급, 자동 단계 포함 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 턴 경계, 보급 장비, 재고 소비를 연결해야 한다. |
| 거리 안에서는 창고, 밖에서는 이동선 물자, 생산물 직송 금지 | 미구현 | `Private/Outpost/OutpostSortie.cpp` | 버리고 새로 만든다 | 출격 보상 반입과는 흐름이 다르다. 별도의 물자 공급원 선택이 필요하다. |
| 무인 격파는 기체·칩 영구 손실, 파일럿 탈출·기체 수리로 복귀 | 미구현 | `Private/Units/CombatUnit.cpp::ResetForTraining`, `Private/Combat/SquadBattle.cpp::CheckBattleResult` | 버리고 새로 만든다 | 데모에는 전투 간 손실과 탑승 상태가 없다. |
| 수리·칩 재제작은 물자와 거점 시간 소비, 수리 중 출격 금지 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 거점 작업과 기체 상태를 연결하는 출격 제한이 필요하다. |
| 차량·드론·메카 공통 프레임+파츠, 보병 없음 | 부분 일치 | `Public/Assembly/AssemblyDefinition.h`, `Public/Units/CombatUnit.h` | 고쳐 쓴다 | 공통 장착 검증은 있으나 프레임과 이동 유형별 유닛 모델은 아직 없다. |
| 프레임의 보행·차륜·궤도·비행 유형 및 SS~LL 보정 | 미구현 | `Public/Assembly/AssemblyDefinition.h`, `Public/Assembly/PartDefinition.h` | 고쳐 쓴다 | 공통 조립 데이터에 프레임 유형과 크기 태그를 추가할 수 있다. |
| 프레임별 슬롯 목록으로 부위 정의 | 부분 일치 | `Public/Assembly/AssemblyDefinition.h`, `Private/Assembly/AssemblyDefinition.cpp` | 고쳐 쓴다 | 장착 목록과 슬롯 호환 검사가 있다. 슬롯 구조와 개별 프레임의 기본 스탯을 분리한다. |
| 파일럿 영역별 S~D 랭크, 장비와 교육으로 성장 | 미구현 | `Public/Units/PilotDefinition.h` | 고쳐 쓴다 | 이름과 턴 AP 가산만 있는 파일럿 데이터 정의를 확장한다. |
| AI 칩을 사용하는 무인 3기 분대, 대형 유지·개별 행동 후 다음 턴 복귀, 연구로 칩 랭크 상승 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 분대·칩·대형 이동·복귀 상태가 필요하다. |
| 출격 전체를 부대로 묶고 철수와 보급 물자를 공유 | 부분 일치 | `Private/Outpost/OutpostSortie.cpp`, `Public/Combat/SquadBattle.h` | 고쳐 쓴다 | 출격 상태와 전투 측별 로스터는 있지만 물자와 철수의 단위는 아직 없다. |
| 청크 1개는 필수/우선 조건 0~2개와 이동 의도+사격 규칙, 위에서부터 판정, 마지막에 무조건 기본 청크 | 부분 일치 | `Public/Combat/Chunks/CombatCommandSet.h`, `Private/Combat/SquadBattle.cpp::ExecuteEnemyTurn` | 고쳐 쓴다 | 에셋 순서와 무조건 조건을 재사용한다. 현재 하나의 조건과 단일 동작 열거형이며 기본 청크 강제나 필수/우선 구분이 없다. |
| 유닛 차례 시작 시 청크 한 번 판정, 이동이 끊기면 사격 표적만 재선택 | 불일치 | `Private/Combat/SquadBattle.cpp::ExecuteEnemyTurn`, `Private/Combat/CombatTurnTraining.cpp::ExecuteOpponentAction` | 고쳐 쓴다 | 소대전은 행동 이후 규칙 판정을 다시 예약한다. 차례 중 선택된 의도를 보존하도록 바꾼다. |
| 유닛당 별도 반응 규칙 하나 | 불일치 | `Public/Combat/Chunks/CombatCommandSet.h`, `Private/Combat/CombatTurnManager.cpp::ReserveDirectReaction` | 고쳐 쓴다 | 반응이 청크의 동작 중 하나이자 별도 수동 예약이다. 유닛 단위 상설 반응 규칙에 연결한다. |
| 필수 조건은 AND 기본, OR 게이트는 연구로 추가 | 미구현 | `Public/Combat/Chunks/CombatCommandSet.h` | 고쳐 쓴다 | 현재 조건 하나만 받아 결합 로직과 잠금 상태가 없다. |
| 지휘 랭크별 청크 상한 D 2/C 3/B 4/A 5/S 6, 연구 +2, 보조분대원은 AI 칩 랭크 | 미구현 | `Public/Combat/Chunks/CombatCommandSet.h`, `Public/Units/PilotDefinition.h` | 고쳐 쓴다 | 임의 길이 규칙 배열에 상한을 추가하고 파일럿·칩 데이터와 연결한다. |
| 자동 청크의 정지 행동만 반응 사격 상한 +1 | 미구현 | `Public/Combat/Chunks/CombatCommandSet.h` | 고쳐 쓴다 | 정지 동작과 사수별 상한을 추가한 뒤 자동 청크에서만 가산한다. |
| 적도 같은 청크를 쓰며 플레이어에게 숨기고 디버그로 검증 | 부분 일치 | `Private/Combat/SquadBattle.cpp::ExecuteEnemyTurn`, `Private/Combat/CombatTurnTraining.cpp::UpdateReadout` | 고쳐 쓴다 | 적 조건 에셋은 있으나 아군과 공유되는 실행기가 없다. 전투 HUD의 전술 이름과 디버그용 상세 청크를 구분한다. |
| 슬라이스는 아군 5기 대 적 5~6기, 명령 3, 탐색 조우전에서 적 전멸 | 불일치 | `Public/Combat/SquadBattle.h`, `Private/Combat/SquadBattle.cpp::CheckBattleResult` | 버리고 새로 만든다 | 데모는 부위 전투와 전멸 승리를 검증하는 2대2 훈련이다. 신규 진영 턴 슬라이스를 별도 맵에서 검증한다. |
| 슬라이스 높이 3단·직사·곡사·시야, 엄폐·은폐·보급·보조분대원·연구·정찰기 제외 | 부분 일치 | `Private/Combat/CombatTurnManager.cpp::CheckDirectAttackSpace`, `::TryMoveUnit` | 고쳐 쓴다 | 직사 판정과 시야 트레이스를 활용하되 신규 맵의 높이·곡사·인식 검사와 대상 범위를 명시한다. |
| 슬라이스 탄약은 5턴 기준, 열은 필드만 | 미구현 | `Public/Assembly/WeaponPartDefinition.h` | 고쳐 쓴다 | 현재 탄약 잔량과 열 필드가 없다. |
| 슬라이스 청크 4~6종, 상한 고정, 적과 공용 | 부분 일치 | `Public/Combat/Chunks/CombatCommandSet.h`, `Private/Combat/SquadBattle.cpp::ExecuteEnemyTurn` | 고쳐 쓴다 | 데모의 적 동작 종류 4개는 설계 청크 유형 정의에 해당하지 않는다. 원본 확인 후 공통화한다. |
| M3 지형물 2~3개와 무기 1종으로 파괴 검증 | 부분 일치 | `Private/Combat/DestructibleCover.cpp`, `Private/Combat/SquadBattle.cpp::TryPlayerAttackCover` | 고쳐 쓴다 | 기존 구성은 단일 엄폐 표적을 대상으로 한다. M3 자산과 게이트는 원본 문서 확인이 필요하다. |

### 4. 커스텀 메카 제작

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| 격납고에서 프레임·파츠를 조립하고 출격 | 부분 일치 | `Private/Combat/CombatTurnTraining.cpp::TrySelectTrainingAssembly`, `::TrySelectTrainingPart`, `::TryBeginTrainingCombat` | 고쳐 쓴다 | 프리셋 선택·부품 교체·출격을 재사용할 수 있다. 독립 프레임 선택과 격납고 화면이 필요하다. |
| 슬라이스 슬롯 8개, 파츠 18~22개 | 불일치 | `Public/Assembly/AssemblyDefinition.h`, `Public/Assembly/PartDefinition.h`, `Content/MechaSRPG/Mecha/Parts` | 고쳐 쓴다 | 데모 파츠 에셋은 메카 7종이다. 슬롯 종류 열거형은 6개이며 실제 장착점 수와는 다르다. 슬롯 8개의 정확한 목록은 원본 확인이 필요하다. |
| Head 센서, Body 기본 프레임, Thruster 슬롯 | 부분 일치 | `Public/Assembly/PartDefinition.h`, `Private/Units/CombatUnit.cpp::GetTurnActionPointBudget`, `Content/MechaSRPG/Mecha/Parts` | 고쳐 쓴다 | 슬롯 종류는 있으나 센서·프레임·스러스터의 메카 스탯 반영은 구현되지 않았다. |
| 데이터만으로 파츠 추가, 한 파츠에 한 폴더 | 부분 일치 | `Public/Assembly/PartDefinition.h`, `Private/Assembly/AssemblyDefinition.cpp`, `Content/MechaSRPG/Mecha/Parts` | 고쳐 쓴다 | 파츠 정의와 폴더 규칙은 재사용한다. 현재 훈련 맵은 장착 후보를 명시적으로 참조하므로 새 에셋이 격납고에 자동 표시되는 경로는 검증되지 않았다. |
| 본편은 프레임·파츠 제작 상한, 슬라이스는 보유 수량 상한 | 부분 일치 | `Private/Combat/CombatTurnTraining.cpp::HasFabricatedParts`, `Private/Production/ResourceInventoryComponent.cpp` | 고쳐 쓴다 | 제작 부품의 자원량 대비 동시 장착 수는 검증하나 설계의 보유·제작 상한은 따로 없다. |
| 보조분대원은 양산형 청사진으로 제조 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 현재는 부품 레시피이며 무인 기체 단위 양산 청사진과 구분된다. |
| 원주생물 생체 소재는 유니크 파츠 전용, 거점 건물에 사용 금지 | 미구현 | `Private/Production/FactoryStation.cpp`, `Private/Production/FactoryConstructionSite.cpp` | 고쳐 쓴다 | 기존 자원·레시피의 재사용이 가능하나, 생체 소재 계열과 용도 제한은 별도로 검증해야 한다. |

### 5. 시간

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| §5.1 단일 시계에서 1틱 = 실제 10초 = 전투 1턴, 60틱 = 하루, 화면에는 24시간 시계만 표시 | 미구현 | 생산은 레시피 주기 타이머 [FactoryStation.cpp](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L105), 탐사는 항해 타이머 [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L118), 전투는 독립 순서 진행 [CombatTurnManager.cpp](../../Source/MechaSRPG/Private/Combat/CombatTurnManager.cpp#L358) | 버리고 새로 만든다 | 현재 각 타이머에 공통 틱 또는 전투 턴 연동이 없다. 공통 시간 모델을 먼저 정착시키고 생산·탐사·전투 진행과 24시간 표시 연결. |
| §5.2 일시정지와 빨리 감기, 빨리 감기 배율 미정 | 미구현 | [공장](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L97)과 [탐사선](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L130)은 각 작업만 정지하거나 반복을 해제한다. | 버리고 새로 만든다 | 작업별 타이머 취소는 시계 전체의 일시정지가 아니다. 공통 시계 도입 후 게임 일시정지와 가속 상태를 구현하고 배율은 결정 대기. |
| §5.3 게임 내 100일 개척 기한, 전투 포함 실제 약 30시간의 런 | 미구현 | [OutpostCheckpoint.h](../../Source/MechaSRPG/Public/Outpost/OutpostCheckpoint.h#L16)의 저장 모델에 경과 일수나 기한이 없고 [OutpostSortie.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSortie.cpp#L25)는 개별 전투 결과만 처리한다. | 버리고 새로 만든다 | 개별 전투와 저장의 반복만으로 게임 일수나 런 길이를 검증할 수 없다. 런 모델에 100일 기한과 종료 처리를 추가하고 실제 플레이 시간은 런 검증에서 측정. |

### 6. 거점 건설과 전력

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| §6.1 메인 거점은 개척선 코어, 서브 거점은 정착 이동선 코어, 이외 자원수집기지·배송기지 | 미구현 | [FactoryConstructionSite.cpp](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L38)는 설치 지점에서 생산 설비를 생성하고 [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L68)는 탐사선을 건조한다. 거점 유형·코어 인스턴스는 확인되지 않는다. | 버리고 새로 만든다 | 자원 설비 하나의 건설은 독립 거점 생성이나 코어 규칙을 대체하지 않는다. 개척선과 정착 이동선을 별도 코어 유형으로 모델링하고 거점 유형을 데이터로 정의. |
| §6.2 거점별 발전시설, 거점 간 송전, 송전 범위 내 건설, 승급으로 범위 확장 | 미구현 | [FactoryConstructionSite.cpp](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L48)는 계획·공유 재고·격돌 여부만 검증한다. | 버리고 새로 만든다 | 송전이나 전력 상태가 지금 건설 허가에 영향을 주지 않는다. 2단계 기술 검증에서 발전·송전 범위를 건설 가능 영역 평가에 연결. |
| §6.3 처음부터 전투와 동일한 3D 맵 위에서 건설 | 부분 일치 | [FactoryConstructionSite.cpp](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L68)는 월드에 실물 설비를 놓는다. [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L80)는 소대 출격에 별도 레벨을 연다. | 고쳐 쓴다 | 통합 훈련의 건설과 훈련 전투는 한 월드에 있지만 별도 소대전 전환은 실제 거점 방어 검증을 제공하지 않는다. 기존 현장 배치 프로토타입을 재사용하고 본 거점 방어전이 같은 배치를 사용하는지 검증. |
| §6.4 물자를 써서 메인·서브 거점을 승급하고 송전 구역·인프라 상한·연구 범위를 늘림, 임시 10단계 | 미구현 | [FactoryConstructionPlan.h](../../Source/MechaSRPG/Public/Production/FactoryConstructionPlan.h#L11)의 비용은 단일 설비 건설용이며 [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L160)의 투자는 탐사 수율 변경용이다. | 버리고 새로 만든다 | 설비 건설·지역 개발에 쓰는 자원 차감으로 거점 등급 승급을 검증할 수 없다. 거점 등급과 각 효과를 분리하고 단계 수 10을 임시 데이터로 기록. |
| §6.5 관리인원이 건설하며 거점별 슬라이더로 건설·연구 인원을 자동 배치 | 미구현 | [FactoryConstructionSite.cpp](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L48)는 비용 교환에 성공하면 즉시 생성한다. 건설·연구 인원 데이터와 배분 UI는 확인되지 않는다. | 버리고 새로 만든다 | 현 구현에는 작업 인력·시간 및 할당 변화가 건설에 영향을 주는 경로가 없다. 인력과 공통 시계가 생긴 뒤 거점별 할당과 건설 진행을 연동. |

### 7. 공장 자동화

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| §7.1 풀 컨베이어와 시설별 입력·출력 포트, 생산과 경작에는 인력 불필요 | 부분 일치 | [FactoryStation.cpp](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L64)는 공용 창고를 참조하며 [완료 사이클](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L126)은 인력 없이 공용 재고를 직접 교환한다. 컨베이어·포트·경작은 확인되지 않는다. | 고쳐 쓴다 | 인력 불필요 중 생산은 충족하지만 물품의 시설 간 이동과 경작에 대한 실행 경로가 없다. 기존 재고 교환을 시험 대조점으로 보존하고 2단계에서 벨트 및 양방향 포트의 실물 물류를 검증. |
| §7.2 첫 구현에서 입체 교차, 벨트 속도 등급, 좌우 두 줄 제외 | 미구현 | [FactoryStation.cpp](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L64)의 운송은 공유 재고 접근이며 소스·콘텐츠에서 벨트 계층은 확인되지 않는다. | 그대로 둔다 | 벨트가 없어 현재 제외 준수 여부를 실제 벨트 구현에서 검증할 수 없다. 초기 벨트 검증의 명시적 제외 범위로 유지. |
| §7.3 설치 시 추천만 자동화, 이후 수동 변경 가능, 시설 내 입출력품 창고 반환 및 공간 부족 시 차단·안내 | 부분 일치 | [FactoryStation.cpp](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L157)는 수동으로 두 레시피를 고르지만 가동 중에는 먼저 정지해야 한다. [완료 처리](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L126)는 공용 재고에 직접 교환하여 시설 버퍼와 반환 검증이 없다. | 고쳐 쓴다 | 수동 선택은 작동하지만 설계의 변경 가능 시점과 재료·완제품 반환 규칙을 제공하지 않는다. 포트·시설 버퍼 도입 후 추천과 확정 선택을 분리하고 변경 시 반환을 원자적으로 검증. |
| §7.4 거점 간 물자 이동 시간은 거리에 비례 | 미구현 | [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L104)는 목적지 에셋의 고정 탐사 시간을 사용한다. 거점 간 출발·도착 재고와 거리 계산이 확인되지 않는다. | 버리고 새로 만든다 | 지역별 고정 탐사 타이머는 두 거점 간 거리 기반 운송과 다른 흐름이다. 복수 거점 및 거리 모델 이후 운송 작업과 이동 시간을 정의. |
| §7.5 전장은 거점 외곽에 한하며 벨트와 화물은 전투 화면에 미표시 | 미구현 | [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L80)는 별도 소대전 맵으로 전환한다. [FactoryStation.cpp](../../Source/MechaSRPG/Private/Production/FactoryStation.cpp#L64)는 화면에 표시할 벨트·화물 운송 데이터를 만들지 않는다. | 버리고 새로 만든다 | 별도 전투 레벨에서 물류가 안 보이는 현상만으로 동일 거점 외곽 규칙을 충족할 수 없다. 동일 맵의 외곽 전투 경계를 정하고 벨트·화물 표시 제외를 방어전으로 확인. |

### 8. 인력, 생존, 연구

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| §8.1 관리인원의 정기 도착, 건설·연구 배치와 거점 소속, 파일럿 유닛 조종 | 부분 일치 | [CombatUnit.cpp](../../Source/MechaSRPG/Private/Units/CombatUnit.cpp#L26)와 [SquadBattle.cpp](../../Source/MechaSRPG/Private/Combat/SquadBattle.cpp#L96)에 파일럿 배치가 있다. 관리인원은 [건설](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L48)과 저장에서 사용하지 않는다. | 고쳐 쓴다 | 파일럿 배치만 실행되며 주기적으로 도착하는 관리인원은 모델링되지 않는다. 파일럿 배치를 보존하고 관리인원 도착·거점 소속·작업 배정을 별도 도입. |
| §8.2 메인·서브 거점 사이 인원은 연락선으로 이동하며 시간은 거리에 비례 | 미구현 | [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L94)는 지역 탐사와 자원 화물만 처리한다. 인원, 연락선 및 거점 간 이동은 확인되지 않는다. | 버리고 새로 만든다 | 자원 탐사선에 인원 운송이나 거리 계수가 없다. 복수 거점과 인력 소속을 구현한 후 연락선에 거리 기반 인원 이동을 연결. |
| §8.3 생존 수치는 공복도·사기·주거 상한이며 피로는 제외 | 미구현 | [PilotDefinition.h](../../Source/MechaSRPG/Public/Units/PilotDefinition.h#L7)와 [OutpostCheckpoint.h](../../Source/MechaSRPG/Public/Outpost/OutpostCheckpoint.h#L16)에 세 생존 수치가 없다. 피로 구현도 확인되지 않는다. | 버리고 새로 만든다 | 불필요한 수치가 없더라도 필수 세 수치가 비어 있다. 인력 모델에 세 수치만 도입하고 피로는 제외로 유지. |
| §8.4 정시 코어 식사, 음식과 물 별도 재고지만 함께 소비, 식당·갈증 없음, 미식사 공복 누적 및 최대치 후 이탈 | 미구현 | [ResourceInventoryComponent.cpp](../../Source/MechaSRPG/Private/Production/ResourceInventoryComponent.cpp#L21)가 일반 자원 교환을 제공하지만 코어·식사·공복·이탈 실행 경로가 확인되지 않는다. | 버리고 새로 만든다 | 일반 자원 교환은 재사용 가능하나 시간과 인력에 연결되지 않았다. 공통 시계와 코어·인력 도입 후 음식·물의 동시 교환과 공복 상태 전이를 검증. |
| §8.5 공복·사기에 따른 스탯 하락과 합산 배율 하한, 수치 미정 | 미구현 | [CombatUnit.cpp](../../Source/MechaSRPG/Private/Units/CombatUnit.cpp#L20)의 턴 예산은 파일럿 보너스만 반영하고 생존 상태를 참조하지 않는다. | 버리고 새로 만든다 | 기존 AP 보정은 공복과 사기 보정이 아니다. 생존과 전투 스탯 사이의 적용 위치부터 설계에 맞추고 미확정 수치는 결정 대기. |
| §8.6 거점별 주거 상한, 정기 도착 제한, 초과 시 7일 유예 뒤 자진 복귀, 파일럿도 상한에 포함 | 미구현 | [OutpostCheckpoint.h](../../Source/MechaSRPG/Public/Outpost/OutpostCheckpoint.h#L16)는 거점별 인원·주거 상태·초과 유예 기간을 기록하지 않는다. | 버리고 새로 만든다 | 파일럿을 집계하는 규칙과 초과 시 어떤 파일럿이 이탈하는지는 별개의 결정이다. 인력 소속과 일수 기반 수용량 평가를 구현하고 파일럿 초과 처리의 미정 항목은 결정 대기. |
| §8.7 행성 공통 연구, 인원 시간과 물자를 소모하며 런 사이에는 유지하지 않음 | 미구현 | [OutpostSurveyDock.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSurveyDock.cpp#L160)는 자원을 써서 지역 수율을 올리며 연구 진행이나 인원 시간을 기록하지 않는다. | 버리고 새로 만든다 | 지역별 일회성 투자를 행성 전체 연구나 런 초기화로 볼 수 없다. 공통 시계와 런 상태에 행성 연구를 추가하고 런 종료 시 초기화 확인. |

### 9. 거점 방어와 습격

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| §9.1 25일마다 모든 거점에 같은 날 습격, 탐색 조우전과 분리 | 미구현 | [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L80)는 플레이어가 선택한 소대전에 출격하며 일수 기반 동시 이벤트는 확인되지 않는다. | 버리고 새로 만든다 | 현재 전투 진입은 선택 입력이며 날짜·동시성·분리된 습격 상태가 없다. 공통 시계와 복수 거점 이후 습격 스케줄러를 조우전과 별도 추가. |
| §9.2 위협도는 선형 발전도 항과 날짜 항의 합, 발전도는 승급 진행도와 전기 발전량 기반 | 미구현 | [FactoryConstructionPlan.h](../../Source/MechaSRPG/Public/Production/FactoryConstructionPlan.h#L11)와 [SquadBattle.cpp](../../Source/MechaSRPG/Private/Combat/SquadBattle.cpp#L466)에 승급·발전량·날짜로 위협도를 산정하는 경로가 없다. | 버리고 새로 만든다 | 확정된 선형 구조와 아직 정하지 않은 계수를 분리해야 한다. 공통 시계와 승급·전력 구현 후 두 항을 연결하고 비중·측정 시점은 결정 대기. |
| §9.3 습격 위협도 예고는 기본 5일 전이며 연구로 최대 10일까지 확장 | 미구현 | [SquadBattle.cpp](../../Source/MechaSRPG/Private/Combat/SquadBattle.cpp#L499)의 결과 표시 및 [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L66)의 출격지 표시에 미래 습격 일정이나 연구 적용이 없다. | 버리고 새로 만든다 | 기존 전투 결과나 목적지 텍스트는 미래 위험도 예고가 아니다. 습격 스케줄과 연구가 마련된 뒤 예고 노출 창을 검증. |
| §9.4 방벽·방어타워·유닛 출격으로 방어, 탑 수 제한은 송전 범위, 시설 투자로 방어 가능 | 부분 일치 | [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L80)에 유닛 출격 경로가 있으나 습격 방어로 연결되지 않는다. [FactoryConstructionSite.cpp](../../Source/MechaSRPG/Private/Production/FactoryConstructionSite.cpp#L48)에 방벽·타워·송전 제약이 없다. | 고쳐 쓴다 | 일반 전투 출격은 존재하나 방어 수단과 자동 방어 성과는 검증되지 않았다. 출격 경로의 재사용 적합성을 확인하고 방어 시설과 전력 제한을 같은 방어 검증에 연결. |
| §9.5 방어전은 실제 거점 배치 위의 외곽에서 진행 | 미구현 | [DefaultGame.ini](Config/DefaultGame.ini#L7)는 거점과 소대전·지역 출격의 별도 맵을 쿠킹하며 [OutpostCheckpoint.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostCheckpoint.cpp#L94)는 레벨을 연다. | 버리고 새로 만든다 | 현재 별도 소대전은 저장된 거점 배치의 방어 테스트가 아니다. 실제 건설된 거점 배치와 외곽 전투를 함께 사용하는 검증 씬을 만든다. |
| §9.6 적의 안쪽 경계 통과 시 이탈 및 개체 위협도 기반 코어 피해, 회복 없음, 느린 수리와 연구 단축, 서브 거점 동일 | 미구현 | [SquadBattle.cpp](../../Source/MechaSRPG/Private/Combat/SquadBattle.cpp#L466)는 양측 생존 여부로 결과를 정한다. 경계 통과, 코어 피해, 수리 경로는 확인되지 않는다. | 버리고 새로 만든다 | 현재 전투 결과에는 방어 침투와 영속적인 코어 피해가 반영되지 않는다. 외곽 전투 경계와 코어 HP부터 연결하고 수리·위협도 환산 수치는 결정 대기. |
| §9.7 부재 거점은 메카·분대원·방벽·타워 방어력 대 적 위협도를 수치 비교, 실패 시 비율 자원 손실, 현재 거점도 조건 충족 시 자동 방어 | 미구현 | [OutpostSortie.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSortie.cpp#L25)는 개별 출격 복귀와 승리 보상을 처리하며 거점별 자동 판정·손실 경로가 확인되지 않는다. | 버리고 새로 만든다 | 승리 보상 입금만으로 자동 방어 및 실패 손실을 판단할 수 없고 환산·비율은 미정이다. 거점 방어력과 위협도 모델이 생긴 뒤 부재·현재 거점의 공통 평가를 만든다. |
| §9.8 별도 예고된 철거 웨이브에서 방어 실패 시 거점 철거 | 미구현 | [SquadBattle.cpp](../../Source/MechaSRPG/Private/Combat/SquadBattle.cpp#L466)는 일반 승패를, [OutpostSortie.cpp](../../Source/MechaSRPG/Private/Outpost/OutpostSortie.cpp#L25)는 복귀를 처리한다. 철거 웨이브·거점 철거 상태는 확인되지 않는다. | 버리고 새로 만든다 | 고정된 특수 웨이브 규칙과 철거 후 처분의 미정 항목을 구분해야 한다. 일반 습격과 별도의 이벤트 유형을 두되 메인 거점 및 철거 후 생존 자산 처리는 결정 대기. |

### 10. 이동선과 탐색

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| 지상 항공모함에 메카·파일럿·분대·보급 및 개척 물자 적재 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 항모의 적재 목록과 인력 배치를 별도 상태로 모델링해야 한다. |
| 런 시작 시 이동선이 없고 메인 거점에서 건조 | 부분 일치 | `Private/Outpost/OutpostSurveyDock.cpp`의 `TryBuildVessel`, `Public/Outpost/OutpostSurveyDock.h`의 `bVesselBuilt` | 고쳐 쓴다 | 미건조 초기 상태와 재료 교환은 재사용할 수 있다. 현재는 거점의 탐사선을 즉시 건조한다. |
| 탐색 시 플레이어가 이동선을 직접 이동 | 불일치 | `Private/Outpost/OutpostSurveyDock.cpp`의 `TryDispatchSurvey`, `BeginSurveyTimer` | 버리고 새로 만든다 | 현재 입력은 목적지의 자원 회수 타이머를 시작하며 위치나 이동을 표현하지 않는다. |
| 전투에서 느린 모선으로 참가하고 명령 자원에 따라 수동·청크 행동 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 탐사선 액터와 전투 조작 모델이 연결되어 있지 않다. |
| 예정지에 정착한 이동선은 영구 고정된 코어가 되며 추가 정착에는 새 이동선 필요 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 정착과 시설·거점으로의 상태 전이가 필요하다. |
| 탐색 중인 이동선은 한 척이며 코어는 제외 | 부분 일치 | `Private/Outpost/OutpostSurveyDock.cpp`의 `IsSurveying`, `TryDispatchSurvey` | 고쳐 쓴다 | 현재는 선착장당 동시 타이머를 막는다. 확정 규칙은 런 전체에서 탐색선과 정착 코어를 구분한다. |
| 정착 시 적재 메카·파일럿이 수비 인력이 되며 파일럿은 연락선, 메카는 다른 이동선으로 이전 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 적재 인력을 거점 소유로 전환하고 운송 유형을 구분해야 한다. |
| 2D 칸 맵과 고정 조우 배치 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 현재 지역 전환과 출격 조건에는 행성 위치나 고정 조우 셀이 없다. 칸 모양·크기·이동 규칙은 미정이다. |
| 거점·자원 수집 시설·이동선 주변만 공개하고 안개 속 적은 숨김 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 셀 가시성과 적 표시를 공통 판정으로 제어해야 한다. 방문 이력은 12절 7번에 해당한다. |
| 연구로 이동선 시야 확대 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 연구 상태와 이동선 공개 범위가 필요하다. |
| 행성 2D 속성 맵의 높이·자원·지형을 무작위 생성 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 기존 두 탐사 지역은 지정 에셋이다. |
| 첫 구현의 수제 3D 맵 4장 중 칸 속성에 맞는 맵 선택 | 부분 일치 | `Private/Outpost/OutpostCheckpoint.cpp`의 `IsRegionalSortieSelected`, `TryLaunchSquadSortie` | 고쳐 쓴다 | 소프트 월드 참조와 레벨 전환은 재사용 가능하다. 현재는 선택 항로와 개발 플래그로 두 임무를 고른다. |
| 고립된 사전답사팀을 회수해 파일럿 확보 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 현재 파일럿 배치 해금은 North Ridge 개발 효과다. |

### 11. 런 구조와 메타

| 규칙 | 현재 구현 상태 | 근거 | 추천 | 추천 이유 |
|---|---|---|---|---|
| 회수 자원으로 선단 강화, 런 종료 후 연구와 거점 초기화 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 런과 영구 메타를 나누는 저장 및 종료 처리가 필요하다. 세부 강화는 12절 1번에 해당한다. |
| 런 도중 저장 및 이어하기 | 부분 일치 | `Private/Outpost/OutpostCheckpoint.cpp`의 `SaveCheckpointStock`, `RestoreCheckpoint`, `Public/Outpost/OutpostCheckpoint.h` | 고쳐 쓴다 | 재고·지역·조립 복원은 검증되지만, 날짜 및 다중 거점·인력·연구를 포함하는 런 저장은 없다. |
| 기한까지 코어에 넣은 물자의 티어와 수량을 점수로 환산 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 현재 소대전 보상은 거점 재고에 직접 더해지며 기한·티어·점수 모델이 없다. |
| 패배 시 100일 중 생존일 비율만큼 점수 계산, 상한 80% | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 패배 조건과 일수, 회수 자원으로부터 일관된 영구 점수를 계산해야 한다. |
| 기한 전 조기 복귀 | 미구현 | 해당 코드 없음 | 버리고 새로 만든다 | 복귀 조건은 12절 2번에서 확정될 때까지 구현을 보류한다. |

## 테스트 맵 14개

| 맵 | 추천 | 이유와 목표 |
| --- | --- | --- |
| `L_Test_PartDamage` | 유지 | 부위별 피해, 팔 메시 소실, 초기 상태 복구를 빠르게 재현한다. 직접 키 피해는 테스트 전용 입력이다. |
| `L_Test_CombatTurns` | 수정 | AP를 이동에만 사용하고 사격은 탄약과 턴당 무장 한도로 검증한다. 직접 반응 예약 AP와 유닛별 순차 턴은 새 규칙으로 전환한다. M3 파괴 지형물 픽스처는 보존한다. |
| `L_Test_CombatOpponent` | 수정 | 적 자동 단계와 아군 명령·자동 단계 전환을 재현한다. 적은 한 차례에 청크를 한 번 평가한다. 기존 1 대 1은 빠른 회귀 픽스처로 사용할 수 있다. |
| `L_Test_CombatCommandSet` | 수정 | 현재 우선순위 샘플을 필수·우선 조건, 이동 의도·사격 규칙, 별도 반응 규칙 검증으로 전환한다. 적 청크는 검증용 디버그 표시로 확인한다. |
| `L_Test_PilotBudget` | 수정 | 고정 파일럿 +1 AP 시연을 장비·교육에 따라 달라지는 S~D 분야별 랭크 픽스처로 바꾼다. 이동 AP는 프레임·부품·무게에서 계산한다. |
| `L_Test_LoadoutDuel` | 수정 | 현재 3개 부위의 손상·장착 검증을 보존하면서 프레임 슬롯과 파츠 보유 수량을 검증한다. 첫 슬라이스의 8슬롯 정확 목록은 원본 설계 확인 후 적용한다. |
| `L_Test_WeaponLoadout` | 수정 | 무기 교체, 사거리와 파괴를 보존한다. 발사 AP 비용을 탄약·턴당 발사 한도로 전환한다. 직사·곡사와 센서 인식 범위를 분리한다. 열은 슬라이스에서 데이터 필드로만 둔다. |
| `L_Test_SquadBattle` | 수정 | 현재 2 대 2와 아군 턴 재배열을 진영 단계, 명령 자원, 자동 행동 검증으로 바꾼다. 첫 슬라이스 인원과 턴 제한을 검증하는 조우전이 필요하다. |
| `L_Test_EastBasinSortie` | 수정 | 활용 가능한 지역 전투 지형과 원화는 보존한다. 즉시 항로 개발 조건과 고정 승리 보상은 현 데모 수치로 표시한다. 지역 연결은 2D 칸 맵, 고정 조우, 시야와 이동선 게이트 뒤에 편입한다. |
| `L_Test_Factory` | 수정 | 생산 주기·재료 부족으로 인한 정지는 검증 가치가 있다. 풀 컨베이어, 시설 입력·출력 포트, 설치 시 추천만 하는 레시피와 변경 때 창고 반환을 기술 검증한다. |
| `L_Test_FactoryDeployment` | 수정 | 제작 재고에서 메카 슬롯 장착으로 이어지는 흐름을 3단계 게이트 픽스처로 유지한다. 중앙 재고 직접 변환과 PIE 세션 한정은 현재 훈련 범위다. 실제 생산품·출격 보급 경계를 검증한다. |
| `L_Test_Outpost` | 수정 | 전투 맵 위에 배치한다는 점을 보존한다. 지정 부지 키 건설만 하는 현재 구성을 개척선 코어·송전 건설 범위·관리인원·전투 맵과의 공유로 확장한다. |
| `L_Test_SurveyOutpost` | 수정 | 화물 실패와 재시도는 기반 회귀 검증으로 쓸 수 있다. 수초 단위 왕복으로 재고가 증가하는 규칙은 2D 칸 탐색과 지상 항공모함, 고정 정착 코어, 통합 시간 모델로 전환한다. |
| `L_Test_OutpostDeployment` | 수정 | 기존 데모와 저장 호환을 유지한다. 생산·건설·탐색이 초기 M0~M4 슬라이스의 기본 진입과 게이트를 대신하지 않도록 별도 프로토타입으로 표시한다. 중장기에는 시간·보급·런 상태와 연결한다. |

## C++ 자동화 테스트 8개

| 테스트 등록명 | 추천 | 유지하거나 바꿀 검증 |
| --- | --- | --- |
| `MechaSRPG.Assembly.Definition.MountValidation` | 유지 | 안정적인 파츠 ID, 중복 슬롯 거부, 슬롯 호환성, 부위 HP 격리, 전투 중 재장착 금지, 저장 왕복은 유효하다. 이동선 조립 부분은 새 프레임·이동선 모델 확정 시 분리해 테스트한다. |
| `MechaSRPG.Combat.ActionPoints.TurnBudget` | 수정 | 잔량·상한·음수 검증을 이동 전용으로 보존한다. 사격·반응이 AP를 쓰지 않음, 같은 아군에 반복 명령하면 이동 게이지 상한이 절반이 됨, 명령 자원 이월은 별도 검증한다. |
| `MechaSRPG.Combat.DirectAttack.RangeAndCover` | 수정 | 유효 사거리와 LOS, 명중률 범위, 파괴 상태를 보존한다. 명중·빗나감의 AP 소비 주장과 하향 명중 보정이 없다는 주장을 고친다. 탄약·발사 한도·센서 독립성과 상하향 판정, 곡사에 기대값을 둔다. |
| `MechaSRPG.Combat.Movement.PathAndBudget` | 수정 | 장애물·다른 유닛·지면·실패 시 AP 보존을 유지한다. 분리된 지상 단차 이동 경로를 검증하고, 순간 이동 후 AP 유상 예약 1회라는 주장을 이동 중 포착·유닛별 상한·제압에 의한 이동 게이지 감소로 바꾼다. |
| `MechaSRPG.Combat.PartDamage.PlayWorld` | 유지 | 플레이 입력에서 실제 부위 HP와 메시 상태까지 확인하는 엔드투엔드 픽스처다. UI/입력 마이그레이션 시 키 경로만 조정한다. |
| `MechaSRPG.Combat.TurnOrder.ActionPointHandoff` | 수정 | 무효·중복·격파 로스터 건너뛰기와 종료 시 상태 정리를 보존한다. 시작 순서와 개별 AP 양도, 파일럿 +1 AP 픽스처를 진영 단계 및 자동 AP 최대치→반응 랭크→배치 순서로 바꾼다. |
| `MechaSRPG.Production.Inventory.AtomicExchange` | 유지 | 다중 자원 원자성, 부족 시 부분 차감 금지, 오버플로 실패는 창고와 포트 교환에도 유효하다. 창고 용량과 시설 레시피 전환에 대한 별도 통합 검증을 추가한다. |
| `MechaSRPG.Outpost.Checkpoint.SurveyCargo` | 수정 | 저장 왕복, 실패 후 한 번만 반입, 시작 시 복원 후 저장 허용, 구형 저장 이행을 보존한다. 실시간 2초와 반복 왕복은 프로토타입으로 두고 통합 틱·이동선 상태로 테스트를 이행한다. |

현재 등록에는 명령 청크 선택과 반응 규칙 분리, 5 대 5~6 규모의 첫 조우전, 30기 성능, 소대 출격 보상과 복귀, 풀 컨베이어 기술 검증에 대한 전용 자동화 테스트가 없다. 등록 수에는 C++ 자동화 테스트만 포함했다.

## README 설계 차이와 정정 지점

| 현재 행과 문단 | 차이 또는 분류 |
| --- | --- |
| 3, 프로젝트 개요 | 장르·핵심 기능 열거는 맞다. 전체 런 목표와 솔로 전용, 원주생물, 개척선 코어의 기한과 함락 조건이 빠져 구현 데모와 전체 게임이 구분되지 않는다. |
| 7–8, 도구 요구 사항 | 엔진 5.8은 일치한다. VS 2022 요구와 실제로 검증한 VS 18 환경의 차이를 확인해 적는다. 이는 설계 결정이 아닌 개발 환경 문서 문제다. |
| 23, 기본 실행·쿠킹 | 현재 기본 맵 설명과 별개로 `DefaultGame.ini`는 소대전과 East Basin도 쿠킹 명시한다. 통합 훈련의 부팅은 데모 구성이다. M0~M4 첫 슬라이스가 거점·공장·이동선을 포함한다고 읽히지 않게 분리한다. |
| 31–44, 전투 턴과 파일럿 | AP 사격 소비, 상대 이동 후 수동 예약 반응, 개별 턴 2/3 AP, 파일럿 +1 AP는 설계의 이동 전용 AP, 이동 중 반응, 진영 단계, 분야별 S~D 랭크와 다르다. 100% 명중과 하향 보정이 없는 커브는 테스트 파라미터다. 1.5m 이동 및 6m 사거리는 임시값으로 분류한다. |
| 35, 58, 94 전후, 엄폐와 재출격 | 현재 중앙·측면 파괴 장애물은 M3 파괴 가능 지형으로 분류할 수 있다. 엄폐·은폐 시스템은 슬라이스 이후다. 전투·부위 HP를 무조건 초기화하는 연속 출격은 본편의 수리 및 영구 손실과 다르다. |
| 44–46, 적의 행동과 전술 | 기본 적 자동 행동은 일치한다. 적 명령 순서 설정과 화면에서 플레이어가 고르는 Standard/Opportunist는 디버그 훈련 옵션이다. 확정 청크의 필수/우선 조건, 행동 구조, 한 번 판정, 별도 반응, 랭크 상한이 없다. |
| 48–52, 프리셋·조립 저장 | 프리셋과 부위 HP 갱신은 사용할 수 있다. 몸통과 팔 중심 조립은 첫 슬라이스의 프레임별 8슬롯·18~22파츠 및 보유 수량 모델로 가는 축소 픽스처다. 로컬 조립 저장과 본편 런 저장은 구분한다. |
| 54, 무기 테스트 | Rifle/Cannon이 AP를 쓰는 규칙을 수정한다. 현재 사거리·피해 수치는 임시다. 탄약, 시간, 턴당 발사 제한, 독립 반응 한도, 직사·곡사와 센서 간 차이를 보강한다. |
| 58–64, 소대전·지역 출격 | 2 대 2, 유닛 순서 재정렬, 무장 AP를 쓰는 반응, 고정 광석 4개, East Basin 광석·결정 보상은 현재 데모 흐름이다. 설계상 첫 조우전 5 대 5~6, 명령 자원 3, 진영 자동 순서, 지역별 승리와 턴 제한이 필요하다. 개발 지역으로 바로 전환하는 방식은 2D 칸 탐색과 고정 조우 모델로 옮긴다. |
| 68–72, 공장·건설 | 지정 부지 키 건설, 공유 재고 직접 소비는 현재 구현 설명이다. 거점과 전투가 한 3D 맵을 공유한다는 기준에 맞춰 송전 범위, 코어와 관리인원, 풀 컨베이어·입출력 포트 기술 검증과 별도로 기록한다. |
| 74–76, 82–84, 항해와 지역 개발 | 반복 탐사로 1.5~2초마다 광석·결정을 직접 얻는 방식과 합금 개발로 산출을 즉시 높이는 것은 프로토타입이다. 통합 시간, 이동선 탑재, 2D 칸 지도, 시야와 고정 조우, 정착 후 코어 전환이 확정 설계다. 수치 미정은 그대로 둔다. |
| 78–80, 88–90, 거점부터 출격 | 생산 품목의 장착은 3단계 연결 검증 사례다. 직접 공유 재고 소비, 두 기의 즉시 재출격, 승리 즉시 한 번 입고는 현재 데모 전용이다. 본편의 전투 중 거점 절반 효율과 전투·거점 보급 경계에 맞춰 검증해야 한다. |
| 82, 86, 제련 자동 재개와 전환 | 생산 자동화와 플레이어 레시피 변경은 방향이 맞다. 현재 `I` 경로를 포트가 있는 설비의 입력·출력 반환, 창고 여유 검증으로 확장한다. 생산 중 변경을 막는 현재 데모는 언제든 변경할 수 있다는 확정 규칙과 차이가 있다. |
| 92–96, 상대 전술·Vanguard | 적 청크는 검증 표시에서만 드러난다. North Ridge 개발로 고정 AP 보너스를 얻는 임시 파일럿 게이트는 사전답사팀 회수와 교육·장비 랭크 모델로 옮긴다. |
| 98, 체크포인트 | 런 중 저장 자체는 일치한다. 현재 저장은 제한된 거점 상태 스냅샷이다. 전투·시간·생존·메타를 포함하는 런 상태 보존과 패배 롤백 정책은 별개의 후속 범위다. 이 문단에서 North Ridge만 언급해 앞서 설명한 East Basin 경로 저장과도 서술이 엇갈린다. |
| 100 이후, 구조·컨벤션·LFS | 유지한다. 확정 설계 문서 링크와 설계 미정 항목을 임의로 확정하지 않는 절차를 규칙 섹션에 연결한다. |

디버그 맵과 훈련 맵을 유지하는 동안 README에서 데모 조작과 확정 목표를 분리한다. 우선순위는 M0·M1 전투 기반과 거점 기술 검증 순서에 맞춘다. 본편 수치와 미정 설계를 기존 데모 수치로 확정하지 않는다.

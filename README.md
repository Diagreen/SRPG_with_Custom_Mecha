# SRPG with Custom Mecha (MechaSRPG)

언리얼 엔진 5로 만드는 준실시간 SRPG입니다. 핵심 시스템은 거점 건설, 공장 자동화, 커스텀 메카 제작, 이동선 건조, 지역 개발입니다.

## 요구 사항

- Unreal Engine **5.8** (`MechaSRPG.uproject`의 `EngineAssociation`)
- Windows: Visual Studio 2022 (C++ 게임 개발 워크로드) 또는 JetBrains Rider
- [Git LFS](https://git-lfs.com/)

## 시작하기

```bash
git lfs install
git clone https://github.com/Diagreen/SRPG_with_Custom_Mecha.git
cd SRPG_with_Custom_Mecha
```

1. `MechaSRPG.uproject`를 우클릭하고 **Generate Visual Studio project files**를 실행합니다.
2. 생성된 솔루션에서 `MechaSRPGEditor` / `Development Editor` 구성으로 빌드합니다.
3. `MechaSRPG.uproject`를 열어 에디터를 실행합니다.

## 부위 피해 훈련 맵

콘텐츠 브라우저에서 `MechaSRPG/Maps/Test/L_Test_PartDamage`를 열고, 플레이 시작 위치를 **기본 플레이어 시작 위치(Default Player Start)** 로 설정한 뒤 **Play**를 누릅니다. 게임 뷰포트에 입력이 잡히면 숫자열 `1`은 표적의 왼팔, `2`는 오른팔에 피해를 줍니다. 각 팔은 30 HP에서 시작하며 세 번 맞으면 해당 팔 메시가 사라집니다. 플레이를 다시 시작하면 표적이 초기 상태로 돌아옵니다.

## 전투 턴 훈련 맵

같은 폴더의 `L_Test_CombatTurns`를 열고 기본 플레이어 시작 위치에서 **Play**를 누릅니다. 상단에 활성 유닛과 남은 AP가 표시됩니다.

- `1`은 상대의 왼팔, `2`는 오른팔을 공격합니다. 훈련 맵에서는 공격당 1 AP를 소비하고 10 피해를 줍니다. 사거리는 6m입니다. 장애물로 시야가 막혔거나, 사거리를 벗어났거나, AP가 부족하거나, 파괴된 팔을 선택하면 공격이 거부되고 이유가 표시됩니다.
- `3`은 상대의 몸통을 공격합니다. 몸통은 40 HP에서 시작하고, 파괴되면 상대가 전투 불능이 되면서 승자가 표시됩니다. 새 대전을 시작하려면 PIE를 다시 실행합니다.
- `4`는 중앙 엄폐물을 공격합니다. 엄폐물은 20 HP에서 시작하며, 파괴되면 사격과 이동을 막던 충돌이 해제됩니다.
- 방향키로 활성 유닛을 한 번에 1.5m 이동합니다. 이동당 1 AP를 소비하며, 경로가 막혔거나 목적지에 바닥이 없으면 이동하지 않습니다. 중앙 엄폐물을 돌아 상대가 보이는 위치로 이동할 수 있습니다.
- `R`은 1 AP를 써서 상대 왼팔에 대한 반응 사격을 예약합니다. 상대가 이동을 마치고 사거리 안에서 시야에 들어오면 한 번 발동합니다. 다음 자기 턴이 시작되면 사용하지 않은 예약이 만료됩니다.
- `Enter`를 누르면 턴을 넘깁니다. 남은 AP는 턴 종료 시 사라지며, 새 턴에 유닛 A는 2 AP, 유닛 B는 3 AP를 받습니다.

훈련 맵의 기본 명중률은 100%입니다. 에디터에서 `CombatTurnTraining`의 **Base Hit Chance**를 바꾸거나 **Elevation Hit Penalty** 커브를 지정할 수 있습니다. 커브의 X는 공격자보다 높은 표적과의 높이 차이(cm), Y는 기본 명중률에서 뺄 값(0~1)입니다. 유효한 공격은 빗나가도 AP를 소비합니다.

혼자 연습하려면 같은 폴더의 `L_Test_CombatOpponent`를 엽니다. 플레이어는 유닛 A를 조작하고, 유닛 B는 에디터에 설정한 명령 순서대로 몸통 공격, 접근, 반응 사격 예약을 시도합니다. 행동을 마치면 자동으로 유닛 A의 턴으로 돌아갑니다.

1인 훈련 맵의 두 유닛은 `MechaSRPG/Mecha/Units/DA_Unit_Training`을 시작 조립 데이터로 참조합니다. 이 에셋에서 몸통과 좌우 팔에 맞는 부품 에셋을 바꾸면 다음 플레이부터 부위 HP가 반영됩니다.

`L_Test_LoadoutDuel`에서는 출격 전에 좌우 방향키로 프리셋을 고릅니다. **Balanced**는 몸통 40 HP와 팔당 35 HP, **Armored**는 몸통 50 HP와 팔당 25 HP입니다. 위아래 방향키로 장착 위치를 고르고 쉼표(`,`)·마침표(`.`)로 호환 부품을 바꿉니다. 유닛 A의 HP 표시가 즉시 갱신됩니다. `Enter`로 출격하면 조립이 고정되며, 다른 프리셋을 고르면 편집 전 구성으로 돌아갑니다.

출격한 조립은 로컬 `LoadoutDuel` 저장 슬롯에 자동 저장됩니다. 맵을 다시 열면 마지막으로 출격한 조립을 초기 HP로 불러옵니다. 저장된 프리셋이나 부품을 더 이상 사용할 수 없으면 첫 번째 유효한 프리셋으로 시작합니다.

## 공장 생산 훈련 맵

`MechaSRPG/Maps/Test/L_Test_Factory`를 열고 **Play**를 누릅니다. `E`로 합금 제련을 시작하거나 정지합니다. 한 주기가 완료되면 광석 2개를 합금 1개로 바꾸며, 재료가 모자라면 자동으로 멈춥니다. 진행 중 정지하면 완료되지 않은 주기의 재고는 바뀌지 않습니다.

`L_Test_FactoryDeployment`에서는 `E`로 제련하고 `F`로 공유 창고의 합금 1개를 강화 팔 1개로 제작합니다. 출격 전에 쉼표·마침표로 강화 팔(45 HP)을 장착할 수 있습니다. 양팔에 장착하려면 2개를 제작해야 합니다. 이 훈련의 제작 재고는 해당 플레이 세션에만 적용됩니다.

`L_Test_Outpost`에서는 `E`로 합금을 제련한 뒤 `B`로 지정 부지에 채굴기를 건설합니다. 건설에는 합금 2개가 필요합니다. 완성된 채굴기는 `G`로 시작하거나 정지할 수 있으며, 생산한 광석은 제련 설비와 같은 재고에 들어갑니다.

`L_Test_SurveyOutpost`에서는 합금 2개를 써서 `H`로 탐사선을 건조합니다. 건조 계획에는 유효한 선체와 추진기 장착이 필요합니다. `J`로 North Ridge 탐사를 보내면 2초 뒤 광석 4개가 거점 재고에 들어옵니다. 재고에 반입할 수 없는 화물은 선착장에 남으며 `J`로 다시 반입할 수 있습니다.

첫 탐사 화물을 반입하면 `K`로 합금 2개를 투자해 North Ridge를 개발할 수 있습니다. 이후 탐사에서는 광석 6개를 회수합니다. 개발 상태는 현재 레벨 플레이 세션 동안 유지됩니다.

`L_Test_OutpostDeployment`에서는 거점 건설부터 메카 출격까지 한 세션에서 진행합니다. `E`로 제련한 합금으로 `B`를 눌러 채굴기를 건설하고, `G`로 채굴해 탐사선 건조에 필요한 광석을 확보합니다. `H`·`J`·`K`로 탐사선을 건조하고 North Ridge를 탐사·개발합니다. 탐사에서 얻은 광석을 제련한 뒤 `F`로 강화 팔을 제작하고, 쉼표·마침표로 장착한 뒤 `Enter`로 출격합니다. 채굴기와 탐사선, 제련 설비와 부품 제작기가 같은 재고를 사용합니다.

유닛 A가 통합 훈련 전투에서 승리하면 광석 4개가 공유 재고에 한 번 반입됩니다. 전투 결과에 반입 내역이 표시되며, 보상 광석은 다시 제련에 사용할 수 있습니다.

## 디렉터리 구조

```
MechaSRPG.uproject          프로젝트 정의
Config/                     엔진/게임/입력 기본 설정
Content/                    에셋 (.uasset/.umap은 Git LFS)
Source/
  MechaSRPG.Target.cs       게임 타깃
  MechaSRPGEditor.Target.cs 에디터 타깃
  MechaSRPG/                기본 런타임 모듈
    Public/                 공개 헤더
    Private/                구현
```

## 규칙

폴더 구조, 에셋·클래스 이름, 블루프린트 사용 규칙은 [docs/CONVENTIONS.md](docs/CONVENTIONS.md)를 따릅니다.

## Git LFS와 에셋 잠금

`.uasset`, `.umap`은 바이너리라 병합할 수 없어 `lockable`로 지정되어 있습니다. 편집 전에 잠그고, 커밋 후 해제하세요.

```bash
git lfs lock Content/Maps/Example.umap
git lfs unlock Content/Maps/Example.umap
```

LFS로 추적하는 확장자는 `.gitattributes`를 참고하세요.

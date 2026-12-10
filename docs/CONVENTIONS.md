# 폴더·네이밍 규칙

MechaSRPG 프로젝트의 콘텐츠 폴더 구조, 에셋 이름, C++ 클래스·파일 이름, 블루프린트 사용 규칙이다. 1인 개발이라 규칙은 "나중의 내가 30초 안에 찾을 수 있는가"를 기준으로 최소한만 둔다. 규칙을 바꾸면 이 문서부터 고친다.

기반은 Epic의 [코딩 표준](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine)과 널리 쓰이는 [Allar UE5 스타일 가이드](https://github.com/Allar/ue5-style-guide)이고, 이 프로젝트에 맞게 줄이거나 바꾼 부분만 따로 적는다.

## 0. 공통 원칙

- **이름은 영어·ASCII만.** 에셋, 폴더, 클래스, 변수, 게임플레이 태그 모두. 한글 경로는 쿠킹·LFS·외부 도구에서 문제를 일으킨다. 주석과 문서는 한국어로 써도 된다.
- **PascalCase, 공백 없음.** 구분자는 언더스코어(`_`)를 접두사·변형 구분에만 쓴다. (`SM_Part_Arm_Raider`, `ACombatUnit`)
- **경로는 짧게.** Windows 경로 260자 제한에 걸리지 않도록 `Content/MechaSRPG/` 아래 깊이는 4단계 이내로 둔다.
- **이동·이름 변경은 에디터 안에서만** 하고, 끝나면 해당 폴더에서 *Fix Up Redirectors*를 실행한 뒤 커밋한다. 탐색기나 git으로 `.uasset`을 옮기면 참조가 깨진다.

## 1. 콘텐츠 폴더 구조

```
Content/
  MechaSRPG/                 게임이 쓰는 모든 에셋 (프로젝트 루트 폴더)
    Core/                    게임 모드·인스턴스 BP, 공용 머티리얼, 입력
      Input/                 IA_, IMC_
    Combat/                  전투 규칙 설정 데이터, 반응 사격·명중 커브
      Chunks/                명령 청크 정의 (조건·행동)
      AI/                    적 청크 프리셋
    Mecha/                   메카 조립 관련
      Parts/                 파츠 하나당 폴더 하나 (아래 규칙 참고)
        Head/ Body/ Arm/ Leg/ Thruster/ Weapon/
      Units/                 유닛 프리셋 (아군 기본 로드아웃, 적 유닛 정의)
    Pilots/                  파일럿 데이터
    Environment/             지형물, 파괴 가능 지형물과 파괴 상태 메시
    Production/              생산 설비와 레시피 데이터
      Recipes/               DA_Recipe_
    Outpost/                 이동선 구성과 지역 탐사 데이터
    Maps/                    실제 맵 (L_)
      Test/                  테스트·스트레스 맵 (L_Test_)
    UI/
      Common/ Combat/ Hangar/
    VFX/
    Audio/
    Data/                    여러 시스템이 함께 쓰는 데이터 테이블·커브·전역 설정
  Sandbox/                   실험용. 아무 데서도 참조하지 않으며 쿠킹 제외
  (마켓플레이스·외부 에셋)    받은 폴더 이름 그대로 Content/ 바로 아래에 둔다
```

규칙:

- **기능별로 나누고, 기능 안에서 같이 쓰이는 에셋을 모은다.** 타입별(`Meshes/`, `Materials/`, `Textures/`) 최상위 폴더는 만들지 않는다. 파츠 하나를 고칠 때 메시·머티리얼·데이터를 한 폴더에서 끝내기 위해서다.
- **파츠는 파츠당 폴더 하나.** 예: `Mecha/Parts/Arm/Raider/` 안에 `DA_Part_Arm_Raider`, `SM_Part_Arm_Raider`, `MI_Part_Arm_Raider`, `T_Part_Arm_Raider_BC` 등. 새 파츠 추가 = 폴더 하나 복제가 되도록 한다 (슬라이스 완료 기준 "데이터만으로 파츠 추가"와 직결).
- **외부 에셋은 `MechaSRPG/` 안에 넣지 않는다.** 마켓플레이스 에셋을 옮기면 업데이트·라이선스 추적이 어려워진다. 실제로 쓰는 것만 필요할 때 `MechaSRPG/` 쪽으로 복제(또는 마이그레이트)해서 이름 규칙에 맞춘다.
- **`Sandbox/`는 쿠킹에서 뺀다** (`DefaultGame.ini`의 `DirectoriesToNeverCook`). `MechaSRPG/` 안의 에셋이 `Sandbox/`를 참조하면 안 된다.
- **빈 폴더를 미리 만들지 않는다.** 위 트리는 목표 모양이고, 폴더는 첫 에셋을 넣을 때 만든다. 쓰지 않는 빈 폴더는 구조가 정해졌다는 착각만 준다.

### 맵과 World Partition

전투 맵은 슬라이스 기준으로 작으므로 **World Partition 없이(One File Per Actor 끔)** 만든다. World Partition 맵은 액터마다 `__ExternalActors__` 아래 `.uasset`이 하나씩 생겨 LFS 객체와 커밋 변경 파일이 크게 늘어난다. 맵이 커져서 스트리밍이 필요해지면 그때 다시 판단한다.

## 2. 에셋 이름

형식: `접두사_기본이름_변형_접미사`

- `기본이름`은 그 에셋이 속한 대상. 같은 대상의 에셋은 같은 기본이름을 공유한다. (`SM_Part_Arm_Raider`, `MI_Part_Arm_Raider`)
- `변형`은 같은 대상의 여러 버전. 순번은 두 자리(`_01`), 의미가 있으면 단어(`_Damaged`, `_Destroyed`).
- 파괴 가능 지형물의 파괴 상태 메시는 `_Destroyed` 변형으로 맞춘다. (`SM_Env_Bridge`, `SM_Env_Bridge_Destroyed`)

### 접두사 표

| 종류 | 접두사 | 예 |
|---|---|---|
| 레벨(맵) | `L_` | `L_Combat_Canyon`, `L_Test_Stress30` |
| 블루프린트 (액터·컴포넌트·일반) | `BP_` | `BP_CombatUnit` |
| 블루프린트 인터페이스 | `BPI_` | `BPI_Targetable` |
| 블루프린트 함수 라이브러리 | `BPFL_` | `BPFL_CombatMath` |
| 위젯 블루프린트 | `WBP_` | `WBP_Hangar_PartList` |
| 애니메이션 블루프린트 | `ABP_` | `ABP_Mecha` |
| 데이터 에셋 (인스턴스) | `DA_` | `DA_Part_Arm_Raider`, `DA_Chunk_AttackNearest` |
| 데이터 테이블 | `DT_` | `DT_WeaponStats` |
| 커브 / 커브 테이블 | `Curve_` / `CT_` | `Curve_ElevationHitPenalty` |
| BP 열거형 / 구조체 | `E_` / `F_` | `E_SlotType` (가능하면 C++로) |
| 입력 액션 / 매핑 컨텍스트 | `IA_` / `IMC_` | `IA_MoveCamera`, `IMC_Combat` |
| 스태틱 메시 | `SM_` | `SM_Part_Leg_Strider` |
| 스켈레탈 메시 / 스켈레톤 / 피직스 | `SK_` / `SKEL_` / `PHYS_` | `SK_Mecha_Base` |
| 애니메이션 시퀀스 / 몽타주 / 블렌드스페이스 | `A_` / `AM_` / `BS_` | `AM_Mecha_Fire` |
| 머티리얼 / 인스턴스 / 함수 / 파라미터 컬렉션 | `M_` / `MI_` / `MF_` / `MPC_` | `M_MechaMaster` |
| 텍스처 | `T_` + 접미사 | `T_Part_Arm_Raider_BC` |
| 나이아가라 시스템 / 이미터 | `NS_` / `NE_` | `NS_MuzzleFlash` |
| 사운드 웨이브 / 메타사운드 / 사운드 클래스 | `SW_` / `MS_` / `SCL_` | `MS_Weapon_Rifle` |
| 폰트 | `Font_` | |
| 미디어·기타 | 필요할 때 이 표에 추가 | |

텍스처 접미사: `_BC`(베이스 컬러), `_N`(노멀), `_ORM`(AO·러프니스·메탈릭 패킹), `_E`(이미시브), `_M`(마스크).

### 기본이름 규칙 (게임 데이터)

- 파츠: `Part_슬롯_이름` → `DA_Part_Arm_Raider`. 슬롯 이름은 C++ 슬롯 열거형과 같은 철자를 쓴다 (`Head`, `Body`, `Arm`, `Leg`, `Thruster`, `Weapon`).
- 명령 청크: `Chunk_동사구` → `DA_Chunk_AttackNearest`, `DA_Chunk_RetreatWhenDamaged`.
- 청크 프리셋(자동 행동 세트): `ChunkSet_이름` → `DA_ChunkSet_Assault`, `DA_ChunkSet_HoldRange`.
- 유닛 프리셋: `Unit_진영_이름` → `DA_Unit_Enemy_Raider`, `DA_Unit_Ally_LoadoutHeavy`.
- 파일럿: `Pilot_이름` → `DA_Pilot_Default`.

파츠는 `UPartDefinition` Primary Data Asset으로 작성한다. **파츠 ID 문자열(`Arm_Raider`)은 에셋 이름과 별개로 유지**한다. `UAssemblyDefinition`의 장착 위치에는 `Arm_Left`, `Arm_Right`처럼 서로 다른 ID를 쓰며, 같은 파츠 에셋을 여러 위치에서 참조할 수 있다. 전투 시작 시 유닛은 각 장착 위치에 HP를 복사하므로 전투 중 피해가 공유 파츠 에셋을 바꾸지 않는다.

## 3. C++ 규칙

### 클래스·타입 이름

Epic 코딩 표준을 그대로 따른다.

| 접두사 | 대상 |
|---|---|
| `U` | `UObject` 파생 (컴포넌트, 데이터 에셋, 서브시스템) |
| `A` | `AActor` 파생 |
| `F` | 구조체, 일반 클래스 |
| `E` | 열거형 (`enum class`, `UENUM`) |
| `I` | 인터페이스 |
| `T` | 템플릿 |
| `S` | Slate 위젯 |
| `b` | bool 변수 (`bIsDestroyed`) |

- **프로젝트 접두사(`MS`, `MechaSRPG`)는 붙이지 않는다.** 클래스 이름은 역할로 짓는다 (`ACombatGameMode`, `UCombatUnitComponent`, `UPartDefinition`). 엔진·플러그인 클래스와 이름이 겹칠 때만 구체적인 단어를 앞에 붙여 피한다 (`UPart` 대신 `UPartDefinition`). 기존 `AMechaSRPGGameModeBase`는 템플릿 기본 이름이고, 전투·격납고 게임 모드가 생기면 그쪽으로 대체한다.
- **재사용할 구조는 메카 전용 이름을 쓰지 않는다.** 슬롯·파츠·조립은 이후 이동선 건조에서 재사용하기로 되어 있으므로 `UMechaPartData`가 아니라 `UPartDefinition`, `FSlotLayout`, `UAssemblyComponent`처럼 짓는다. 메카에만 해당하는 것만 `Mecha`를 붙인다.
- 함수는 동사로 시작 (`CalculateHitChance`, `ApplySuppression`). bool을 돌려주는 함수는 질문형 (`IsInSensorRange`, `CanFireDirect`).
- 이벤트·델리게이트: 델리게이트 타입은 `F...Signature` 또는 `F...Delegate`, 브로드캐스트 멤버는 `On...` (`OnUnitDestroyed`).
- 로그 카테고리: `Log` + 시스템 이름 (`LogMechaSRPG`는 공용, 그 외 `LogCombat`, `LogAssembly`, `LogChunkAI`).
- 콘솔 변수: `ms.시스템.이름` (`ms.Combat.ShowReactionFire`).

### 파일·폴더

- **클래스 하나에 헤더·소스 한 쌍**, 파일 이름은 접두사를 뺀 클래스 이름 (`ACombatGameMode` → `CombatGameMode.h/.cpp`). 작은 보조 구조체·열거형은 관련 헤더에 같이 둬도 된다.
- `Public/`과 `Private/` 아래는 같은 하위 폴더 구조를 쓴다.

```
Source/MechaSRPG/
  Public/                    Private/
    Core/                      Core/          게임 모드, 게임 인스턴스, 서브시스템
    Combat/                    Combat/        턴 진행, 반응 사격, 명중·피해 계산
      Chunks/                    Chunks/      명령 청크 조건·행동, 자동 행동 실행기
    Assembly/                  Assembly/      슬롯, 파츠 정의, 스탯 합산, 유효성 검사
    Production/                Production/   생산 레시피, 설비, 재고 교환
    Outpost/                   Outpost/      이동선 건조와 지역 탐사
    Units/                     Units/         유닛 액터·컴포넌트, 부위 HP
    UI/                        UI/            위젯 C++ 베이스 클래스
    Data/                      Data/          공용 데이터 타입, 게임플레이 태그 선언
                               Tests/         자동화 테스트 (Private 전용)
```

- 모듈은 당분간 `MechaSRPG` 하나로 간다. 1인 개발에서 모듈을 미리 쪼개면 빌드 설정과 의존성 관리 비용만 생긴다. 에디터 전용 코드(커스텀 디테일 패널 등)가 생기면 그때 `MechaSRPGEditor` 모듈을 추가한다.
- 자동화 테스트 이름: `MechaSRPG.시스템.내용` (`MechaSRPG.Combat.HitChance.ElevationPenalty`).

### 게임플레이 태그

명령 청크의 조건·행동과 슬롯·무기 분류는 게임플레이 태그로 다룰 가능성이 높아서 루트 이름을 미리 정한다. 태그는 C++(`UE_DEFINE_GAMEPLAY_TAG`)에서 선언하고, `Data/` 폴더의 태그 파일 하나에 모은다.

| 루트 | 용도 | 예 |
|---|---|---|
| `Slot.` | 조립 슬롯 | `Slot.Arm.Left` |
| `Weapon.` | 무기 분류 | `Weapon.Fire.Direct`, `Weapon.Fire.Indirect` |
| `Chunk.Condition.` | 청크 조건 | `Chunk.Condition.EnemyInRange` |
| `Chunk.Action.` | 청크 행동 | `Chunk.Action.Attack.Nearest` |
| `Unit.State.` | 유닛 상태 | `Unit.State.Suppressed`, `Unit.State.LegDestroyed` |
| `Faction.` | 진영 | `Faction.Ally`, `Faction.Enemy` |

## 4. 블루프린트 규칙

슬라이스 문서의 결정("전투 규칙·스탯 계산은 C++, UI·연출은 블루프린트")을 실제 규칙으로 옮긴 것이다.

- **규칙과 계산은 C++, BP는 조립과 연출.** 명중률, 피해, AP 산출, 반응 사격 판정, 청크 판정은 C++에만 있다. BP는 C++ 클래스를 상속해서 메시·이펙트·사운드·UI를 붙이고 수치를 채운다.
- **게임플레이에 쓰는 BP는 반드시 C++ 베이스를 둔다.** `BP_CombatUnit`은 `ACombatUnit`의 자식. BP에서 BP를 상속하는 것은 한 단계까지만.
- **C++가 BP를 직접 알지 않는다.** C++에서 BP 에셋을 하드코딩된 경로로 로드하거나 BP 클래스로 캐스팅하지 않는다. 필요한 클래스·에셋은 데이터 에셋이나 프로젝트 설정의 `TSoftClassPtr`/`TSoftObjectPtr` 속성으로 받는다.
- **레벨 블루프린트에는 아무것도 넣지 않는다.** 맵별 로직이 필요하면 맵에 배치하는 액터(`BP_` 시나리오 액터)로 만든다. 레벨 BP는 다른 곳에서 참조할 수 없어 찾기도 재사용도 안 된다.
- **C++에서 BP로 여는 함수 이름**: BP가 구현하는 이벤트는 `BlueprintImplementableEvent` + `K2_` 접두사 (`K2_OnHitReceived`), BP가 덮어쓸 수 있는 기본 구현은 `BlueprintNativeEvent`. 모든 `UPROPERTY`/`UFUNCTION`에 `Category`를 단다 (`Category = "Combat|Reaction"`).
- **BP 변수·함수 이름**은 C++와 같은 PascalCase. bool은 `bIsX`로 짓는다 (에디터가 `b`를 숨겨 보여준다).
- **BP 안의 매직 넘버 금지.** 밸런스 수치는 데이터 에셋·데이터 테이블·커브에 둔다. M3 밸런스 조정 때 BP를 뒤지지 않기 위해서다.
- **Tick 사용 금지가 기본.** 필요하면 타이머나 이벤트로. 30기 스트레스 테스트 60fps 기준이 있다.
- 노드 그래프가 한 화면을 넘으면 함수로 쪼갠다. 그래도 길면 C++로 옮길 신호로 본다.

## 5. 아직 정하지 않은 것

| 항목 | 정할 시점 |
|---|---|
| 명령 청크의 데이터 구조 (태그 기반인지, 청크 클래스 상속인지) | 유니콘 오버로드 청크 분석 뒤, M1 중 |
| 아트 소스 (직접 제작 대 마켓플레이스) | M3 |

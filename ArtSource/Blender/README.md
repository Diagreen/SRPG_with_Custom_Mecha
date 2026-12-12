# Blender 전투 아트 프로토타입

A 산업형, B 정찰형, C 중장형을 모두 포함한다. Allied 폴더에는 아군 파츠 기본 설계 108종과 좌우 변형을 포함한 에셋 144개가 있다. Native 폴더에는 원주생물 108종이 있다. Blender Asset Browser에서 원본을 열 수 있으며 각 JSON에 분류와 모델 목록이 있다.

Unreal Editor에서 L_Test_BlenderCombatArt를 열면 양측 대표 형상 여섯 개를 비교할 수 있다. L_Test_BlenderSquadA, L_Test_BlenderSquadB, L_Test_BlenderSquadC는 각 계열을 기존 2대2 전투 규칙으로 확인하는 별도 맵이다. 새 맵은 기본 패키징 대상에 추가하지 않았다.

대표 모델은 정적 메시다. 프로토타입 전투 맵에서는 몸통 파괴로 모델 전체가 사라진다. 팔 피해 판정은 기존 규칙을 따르며 모델에서 팔의 소실을 개별 표시하려면 부위별 메시 연결이 필요하다. 전투용 리깅과 애니메이션, 나머지 카탈로그의 개별 Unreal 에셋 등록은 후속 작업이다.

Tools의 두 Blender 생성 스크립트는 Blender 4.5 LTS의 background 모드에서 마지막 인자로 출력 디렉터리를 받는다. Unreal 임포트 스크립트는 여섯 대표 FBX를 Allied_A.fbx부터 Native_C.fbx까지 이름 붙여 놓은 디렉터리를 MECHA_BLENDER_EXPORTS 환경 변수로 받는다.

## 모듈 제작 기준

아군은 여러 기본 프레임을 사용한다. 각 프레임은 장착점 ID, 로컬 트랜스폼, 허용하는 파츠 유형과 호환 규격을 데이터로 정의한다. 파츠는 개별 Blender 에셋과 Unreal 메시를 가지며 자신의 장착 기준점과 규격을 제공한다. A·B·C는 시각 계열이며 프레임 호환 판정은 장착점 규격으로 결정한다.

적도 같은 조립 흐름을 사용한다. 생물 프레임은 몸체와 장착점을 제공하고, 외피·이동기관·감각기관·생체 무장 등은 교체할 수 있는 별도 메시로 제작한다. 모듈 유형의 확정 목록과 각 프레임의 필수 슬롯은 확정 설계를 따른다.

Unreal에서는 프레임과 장착한 파츠마다 별도 메시 컴포넌트를 유지한다. 부품 교체 시 해당 컴포넌트와 관련 스탯이 갱신되며, 파괴 시 그 장착점의 시각 상태가 바뀐다. 저장은 프레임 ID와 장착점별 파츠 ID를 사용한다. 통짜 FBX는 시안 비교용으로 사용한다.

첫 검증은 아군과 적 각각에서 두 개 이상 프레임, 같은 장착점에 호환되는 두 모듈, 호환되지 않는 모듈 한 개를 준비해 수행한다. 호환 부품 교체, 비호환 거부, 저장 복원, 부위 파괴 후 표시를 확인한 뒤 카탈로그 등록을 확대한다. 아군과 적 모두 신규 형상은 분리 메시와 장착점을 기준으로 제작하며, 다른 프레임에 공유할 부품은 각각의 장착 위치에서 접합을 확인한다.

NativeModules.blend는 18개 생물 프레임과 독립 메시 162개를 제공한다. NativeModulesManifest.json에서 프레임별 장착점, 기본 모듈, 호환 후보를 읽을 수 있다. 각 Organ 장착점에는 같은 기준점을 사용하는 교체 후보 6개가 있다. 이 파일과 프리뷰용 기존 Native.blend를 함께 보관한다.

ModuleFBX에는 A·B·C 계열의 Runner와 Sentinel 프레임을 골라 단독 메시 60개를 내보냈다. 프레임은 바닥 기준, 각 모듈은 호환 장착점 기준으로 내보내며 장착점의 프레임 상대 좌표는 NativeModuleExports.json에 있다. export_native_modules.py는 NativeModules.blend를 연 상태에서 실행하며 --frame으로 내보낼 프레임을 선택할 수 있다.

Unreal의 L_Test_NativeModules는 독립 메시 60개를 임포트하고 여섯 생물 프레임에 네 장착점씩 배치한다. 각 Sentinel에는 같은 프레임과 호환되는 대체 생체기관을 배치했다. 이 맵은 Blender에서 가져온 장착 구조를 비교하는 미리보기다. 실제 전투 조립은 L_Test_ModularCombat에서 확인한다. 현재 카탈로그는 생물 프레임 18개와 개별 모듈 메시 216개를 사용하며, 공격기관 108개와 감각기관·이동기관·갑각 각 36개로 구성된다.

Allied/ModuleFBX에는 아군 독립 메시 144개와 몸통 후보 기반 프레임 18개를 기록했다. L_Test_AlliedModules에서 계열당 2개 조립을 볼 수 있으며 후열은 같은 계열의 다른 머리·무장을 장착했다. 장착점 호환 범위는 A·B·C 및 슬롯별 초기 검증 규격이다.

분지와 능선 조우 맵의 적 편성을 확인하려면 Unreal Editor Python에서 "Tools/verify_expedition_modules.py"를 실행한다. 각 조우의 적 5기에서 프레임, 장착점 호환 규격, 개별 메시, 교체형 기관 배치를 검사한다.

## 조립·분해 렌더

[Previews](Previews/)에 아군 3기와 원주생물 3기의 조립·분해 비교를 보관한다. 왼쪽은 기본 장착 데이터로 조립한 상태이고 오른쪽은 같은 메시를 펼친 상태다. 아군은 몸통·머리·좌우 팔·좌우 다리·스러스터·무장이 독립 메시다. 원주생물은 몸체·갑각·이동기관·감각기관·공격기관이 독립 메시다. 원주생물의 여러 다리는 하나의 이동기관 모듈에 속한다.

Blender 4.5에서 저장소 루트 기준으로 다시 렌더링할 수 있다.

```powershell
blender -b --python-exit-code 1 --python ArtSource/Blender/Tools/render_module_assembly.py -- Allied.png --side Allied --frame Allied_A_Body_Standard
blender -b --python-exit-code 1 --python ArtSource/Blender/Tools/render_module_assembly.py -- Native.png --side Native --frame NativeFrame_B_Sentinel
```

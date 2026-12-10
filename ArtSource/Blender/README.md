# Blender 전투 아트 프로토타입

A 산업형, B 정찰형, C 중장형을 모두 포함한다. Allied 폴더에는 아군 파츠 기본 설계 108종과 좌우 변형을 포함한 에셋 144개가 있다. Native 폴더에는 원주생물 108종이 있다. Blender Asset Browser에서 원본을 열 수 있으며 각 JSON에 분류와 모델 목록이 있다.

Unreal Editor에서 L_Test_BlenderCombatArt를 열면 양측 대표 형상 여섯 개를 비교할 수 있다. L_Test_BlenderSquadA, L_Test_BlenderSquadB, L_Test_BlenderSquadC는 각 계열을 기존 2대2 전투 규칙으로 확인하는 별도 맵이다. 새 맵은 기본 패키징 대상에 추가하지 않았다.

대표 모델은 정적 메시다. 프로토타입 전투 맵에서는 몸통 파괴로 모델 전체가 사라진다. 팔 피해 판정은 기존 규칙을 따르며 모델에서 팔의 소실을 개별 표시하려면 부위별 메시 연결이 필요하다. 전투용 리깅과 애니메이션, 나머지 카탈로그의 개별 Unreal 에셋 등록은 후속 작업이다.

Tools의 두 Blender 생성 스크립트는 Blender 4.5 LTS의 background 모드에서 마지막 인자로 출력 디렉터리를 받는다. Unreal 임포트 스크립트는 여섯 대표 FBX를 Allied_A.fbx부터 Native_C.fbx까지 이름 붙여 놓은 디렉터리를 MECHA_BLENDER_EXPORTS 환경 변수로 받는다.

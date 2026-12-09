# MechaSRPG 개발 지침

프로젝트 구조와 빌드 순서는 README.md, 에셋 명명 및 작업 규칙은 docs/CONVENTIONS.md를 따른다.

## Windows 에디터 검증

1. README의 절차로 MechaSRPGEditor를 Development Editor / Win64 구성으로 빌드하고 MechaSRPG.uproject를 연다.
2. 개발 PC에 설치된 agent-desktop CLI를 사용한다. PATH에 등록하지 않은 경우 실행 파일의 절대 경로를 사용한다. 최초 실행 시 `skills get desktop`, `skills get platform`, `status`로 설치 버전의 지침과 접근 상태를 확인한다.
3. `list-windows` 결과에서 프로젝트 에디터 제목과 창 ID를 확인한다. `snapshot --window-id <창 ID> -i`로 버튼이 식별되면 그 결과의 ref로 조작한다. PowerShell에서 ref는 작은따옴표로 감싼다. 화면 전환 후 새 스냅샷으로 결과를 확인한다.
4. 첫 플레이 검증은 에디터에서 플레이 시작, 테스트 맵 표시 확인, 플레이 종료 순으로 진행한다. 화면과 Saved/Logs의 해당 실행 기록을 함께 확인한다.
5. 창은 열거되지만 스냅샷에서 WINDOW_NOT_FOUND가 발생하면 창 ID를 갱신하고 해당 창의 PID가 실행 환경에 보이는지 확인한다. 계속 실패하면 사용 가능한 데스크톱 조작 도구로 진행하고, 검증 결과에 실제 사용한 도구와 확인 범위를 기록한다.

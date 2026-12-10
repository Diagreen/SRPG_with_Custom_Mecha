# MechaSRPG 개발 지침

프로젝트 구조와 빌드 순서는 README.md, 에셋 명명 및 작업 규칙은 docs/CONVENTIONS.md를 따른다.

## 설계 기준

- 게임 규칙의 기준은 docs/design/DECISIONS.md다. 구현이나 README의 훈련 맵 설명이 이 문서와 다르면 이 문서를 따른다.
- 이 문서에 없는 규칙이나 수치가 필요하면 지어내지 않는다. "12. 아직 정하지 않은 것"에 해당하면 작업을 멈추고 질문한다. 그 밖의 수치는 데이터 에셋에서 조정할 수 있는 임시값으로 두고, 임시값임을 PR 설명에 적는다.
- 마일스톤 실행 순서는 M0, M1, 거점 기술 검증, M2~M4다. 요청받은 마일스톤 범위 밖의 시스템을 미리 만들지 않는다.
- 규칙과 계산은 C++에 두고 자동화 테스트(`MechaSRPG.시스템.내용`)를 함께 쓴다. 블루프린트는 연출과 UI에만 쓴다.
- 기존 작품의 메카, 캐릭터, 맵, UI를 모방하지 않는다.

## 작업 방식

- 작업마다 브랜치를 만들고 PR로 올린다. main에 직접 푸시하지 않는다.
- `.uasset`과 `.umap`은 병합할 수 없다. 편집 전에 `git lfs lock`으로 잠그고 커밋 뒤 해제한다.
- 완료를 보고하기 전에 Development Editor / Win64 빌드, `MechaSRPG.` 자동화 테스트 전체, 아래 에디터 검증을 실행하고 결과를 PR 설명에 적는다. 실행하지 못한 검증은 실행하지 못했다고 적는다.

## Windows 에디터 검증

1. README의 절차로 MechaSRPGEditor를 Development Editor / Win64 구성으로 빌드하고 MechaSRPG.uproject를 연다.
2. 개발 PC에 설치된 agent-desktop CLI를 사용한다. PATH에 등록하지 않은 경우 실행 파일의 절대 경로를 사용한다. 최초 실행 시 `skills get desktop`, `skills get platform`, `status`로 설치 버전의 지침과 접근 상태를 확인한다.
3. `list-windows` 결과에서 프로젝트 에디터 제목과 창 ID를 확인한다. `snapshot --window-id <창 ID> -i`로 버튼이 식별되면 그 결과의 ref로 조작한다. PowerShell에서 ref는 작은따옴표로 감싼다. 화면 전환 후 새 스냅샷으로 결과를 확인한다.
4. 첫 플레이 검증은 에디터에서 플레이 시작, 테스트 맵 표시 확인, 플레이 종료 순으로 진행한다. 화면과 Saved/Logs의 해당 실행 기록을 함께 확인한다.
5. 창은 열거되지만 스냅샷에서 WINDOW_NOT_FOUND가 발생하면 창 ID를 갱신하고 해당 창의 PID가 실행 환경에 보이는지 확인한다. 계속 실패하면 사용 가능한 데스크톱 조작 도구로 진행하고, 검증 결과에 실제 사용한 도구와 확인 범위를 기록한다.

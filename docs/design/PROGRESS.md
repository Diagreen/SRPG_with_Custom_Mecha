# 개발 검증 기록

## M1 진영 전투

2026-12-11에 코드 커밋 `7288f0f`로 Win64 Development Editor 빌드와 `MechaSRPG` 자동화 테스트 43개가 통과했다. `agent-desktop`으로 DX12 SM6에서 `L_Test_CombatSlice`를 열고 아군 명령, 아군 자동 행동, 적 자동 행동을 거쳐 한 판을 끝까지 진행했다.

| 턴 | 사용한 명령 자원 | 수동 발사 | 반응 사격 발동 |
| --- | ---: | ---: | ---: |
| 1 | 3 | 3 | 10 |
| 2 | 3 | 1 | 2 |
| 3 | 2 | 2 | 3 |
| 합계 | 8 | 6 | 15 |

제한은 5턴이었고, 3턴에 아군이 전멸해 패배 결과가 표시됐다. 반응 사격 발동 수에는 빗나간 발사가 포함된다. 수동 발사 수는 탄약을 실제로 사용한 발사만 집계했다. 검증 PC의 로컬 산출물은 `Saved/NativeMountVariants/M1MatchPlay.log`와 `Saved/NativeMountVariants/M1MatchResult.png`에 있다.

## 탐색 조우전 철수와 복귀

2026-12-11에 커밋 `dad975d` 빌드로 기존 런 저장본을 별도 검증 폴더에 복제했다. `agent-desktop`으로 거점에서 분지 조우전(F7)에 들어가 5턴까지 진행했다. 결과 화면에 `Retreat | Turn 5/5`가 표시됐고 실행 로그에 화물 손실 저장이 한 번 기록됐다.

| 항목 | 출격 전 | 거점 복귀 | 게임 재실행 |
| --- | ---: | ---: | ---: |
| 이동선 보급품 | 1 | 1 | 1 |
| 건설 화물 | 2 | 1 | 1 |
| 탑승 편성 | 5 | 5 | 5 |

복귀 화면과 실행 로그로 감소한 화물을 확인했다. 보급품 1개는 손실 수량을 내림하는 규칙에 따라 유지됐다. 검증 PC의 로그는 `Saved/NativeMountVariants/ExpeditionRetreatRoute.log`와 `Saved/NativeMountVariants/ExpeditionRetreatRestart.log`에 있다.

## 탐색 조우전 승리와 재진입 차단

2026-12-11에 커밋 `dad975d`의 실행 파일과 격리된 저장본으로 검증했다. 분지 시험 맵 복제본에서 실제 생체 유닛 한 기를 아군 사거리 안에 배치하고 갑각을 치명 부위로 지정했다. `agent-desktop`으로 갑각에 피해 10의 사격을 세 번 가해 1턴에 승리했고, `CentralEncounter` 완료 상태가 저장됐다. 원본 시험 맵은 SHA-256이 동일한 파일로 복구했다.

`Enter`로 복귀하고 `F6`을 열었을 때 행성 지도에 황색 X와 클리어 1개가 표시됐다. 복귀 직후와 게임 재실행 후 각각 F7을 눌러 동일 조우전이 다시 열리지 않는 것을 확인했다. 검증 PC의 로그는 `Saved/NativeMountVariants/ExpeditionVictoryFullRoute.log`와 `Saved/NativeMountVariants/ExpeditionVictoryFullRestart.log`에 있다.

## 에셋 추가만으로 격납고·전투 반영

2026-12-11에 커밋 `fe8bb13`의 검증용 프로젝트에 기존 B 계열 센서 에셋을 복제했다. 표준 파츠 검색 경로인 `Mecha/Parts/Head`에 새 ID `Head_CatalogCheck`를 등록하고 체력 53과 감지 범위 11.3m를 설정했다.

새 에디터 세션의 `L_Test_Hangar`에서 파츠가 검색되고 B 계열 기체에 장착됐다. `L_Test_CombatSlice`에 출격한 1번 기체에서 체력과 장착 메시를 확인했다. 같은 저장본으로 에디터를 다시 시작했을 때 격납고에서도 동일한 체력과 메시가 복원됐다. 검증 전후 게임 모듈 DLL의 SHA-256이 일치했으며 시험 에셋은 검증용 프로젝트에서 제거했다.

검증 PC의 로그는 `Saved/NativeMountVariants/DataOnlyCurrentRetryPlay.log`와 `Saved/NativeMountVariants/DataOnlyCurrentRetryRestart.log`에 있다.

## 남은 검증 및 임시값

- 승리 경로의 기능 검증은 1기 시험 구성으로 진행했다. 기본 5기 배치에서의 승리 플레이 검증과 난이도 조정이 남아 있다.
- 전투의 이동 게이지에는 맵의 `BaseMovementCm` 기본값을 사용한다. 프레임과 무게, 다리, 스러스터를 함께 반영하는 산출식은 확정 후 적용한다.
- 명령 청크의 최종 목록과 탐색 칸 규칙은 별도 설계 결정을 따른다.
